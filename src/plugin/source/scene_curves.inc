// SPDX-License-Identifier: GPL-3.0-or-later
// Inside IncrementalScene. SDK spline interpolation, owned portable snapshot.
maxon::Result<void> RetireCurve(Root& root)
{
 iferr_scope;
 if(root.curveKnown){Word(delta::Curves,root.id,0,0) iferr_return;}
 if(root.curveWarning.IsPopulated()&&!referenceOnly)FeedbackResolved("curve.capture"_s,root.curveContext);
 root.curveWarning=String();
 root.curveOn=false;root.curveBytes=0;root.curveHash=0;root.curveMaterial=0;return maxon::OK;
}
maxon::Result<void> CurveObjectFields(Root& root,BaseObject* object,const Inherited& inheritance)
{
 iferr_scope;
 UChar matrix[48];PutMatrix(matrix,object->GetMg()*root.curveLocal);
 if(!delta::ValidScalar({root.id,delta::Object,1},matrix,48))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: invalid object transform."_s);
 Add({root.id,delta::Curves,delta::curves::Transform},matrix,48) iferr_return;
 const auto state=ResolveObjectSettings(object,inheritance.objectProperties);
 UChar props[16];delta::W32(props,inheritance.visible&&!inheritance.layerExcluded&&!state.excluded?1:0);
 delta::W32(props+4,state.rays);delta::W32(props+8,state.holdout?1:0);delta::W32(props+12,state.passId);
 Add({root.id,delta::Curves,delta::curves::Properties},props,16) iferr_return;
 if(offline){motionFlags.Insert(root.id,state.motionTransform?1u:0u) iferr_return;}
 return Word(delta::Curves,root.id,extra::kGeometryField,state.lightGroup);
}
// Splines enter the curve path (the tag decides ON/OFF); Hair and Fur always render. A generator (Cloner,
// MoSpline, Connect, instance sources...) enters only when its Cyclex Object Tag enables Curves.
static Bool CurveSource(const BaseObject* object)
{
 if(!object)return false;
 if((object->GetInfo()&OBJECT_ISSPLINE)||object->IsInstanceOf(Ohair)||object->IsInstanceOf(Ofur))return true;
 if(!(object->GetInfo()&OBJECT_GENERATOR))return false;
 const BaseTag* tag=object->GetTag(kCinecyclesObjectTagId);
 return tag&&tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED,true)&&tag->GetDataInstanceRef().GetBool(CC_OBJECT_CURVES_ENABLED);
}
// Shared by Spline and Hair: validation, hash dedupe, owned payload publication.
maxon::Result<void> PublishCurve(Root& root,Bytes& bytes,UInt64 stamp,const SplineObject* identity)
{
 iferr_scope;
 namespace f=delta::curves;
 const UInt32 size=UInt32(bytes.GetCount());
 if(!f::Valid(bytes.GetFirst(),size))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: nonfinite/degenerate geometry or invalid radii."_s);
 const UInt64 hash=FoldHash(bytes.GetFirst(),size);
 if(!root.curveOn||hash!=root.curveHash){Add({root.id,delta::Curves,f::Geometry},bytes.GetFirst(),bytes.GetCount()) iferr_return;root.curveHash=hash;}
 root.curveBytes=size;root.curveStamp=stamp;root.curveIdentity=identity;return maxon::OK;
}
// Cinema Hair Material tags (tag -> Mhair material) -> per-strand values Cycles can express:
// thickness (root/tip x thickness curve), colour gradient x brightness, opacity. Tags apply in
// object order; a later tag overrides an earlier one only for the properties its material
// enables (Use Thickness/Color/Transparency). Assignment: All, Percent (hash-based, NOT Cinema's
// random sequence), Selection (hair belongs to the guide with the lowest interpolation weight).
// Clump / Shader assignment, thickness/colour shaders, variation, back colour and lighting are
// not read; each ignored item is reported once as a warning, never silently.
static constexpr Int kLookSamples=32;
struct HairLayer
{
 Bool thickness=false,colour=false,opacity=false;
 Float root=0,tip=0,brightness=1,transparency=0;
 Float curve[kLookSamples],alpha[kLookSamples];
 Vector colours[kLookSamples];
 Bool hasCurve=false,hasGradient=false,hasAlphaGradient=false;
};
static Float HashUnit(UInt32 value,UInt32 salt)
{
 UInt32 x=value*747796405u+salt*2891336453u;x=((x>>((x>>28)+4))^x)*277803737u;x=(x>>22)^x;
 return Float(x&0xFFFFFFu)/Float(0x1000000);
}
maxon::Result<void> SampleGradient(const BaseContainer& material,Int32 id,Vector* colours,Float* alphaOut)
{
 iferr_scope;
 const Gradient* gradient=material.GetCustomDataType<Gradient>(id);
 if(!gradient)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION);
 const maxon::GradientRenderData data=gradient->PrepareRenderData() iferr_return;
 for(Int i=0;i<kLookSamples;++i){const maxon::Color c=data.CalcGradientPixel(Float(i)/Float(kLookSamples-1));if(colours)colours[i]=Vector(c.r,c.g,c.b);if(alphaOut)alphaOut[i]=c.r;}
 return maxon::OK;
}
void CurveDiagnostic(Root& root,BaseObject* object,const String& reason)
{
 if(referenceOnly||reason==root.curveWarning)return;
 FeedbackContext context;
 context.document=document->GetDocumentName().GetString();
 context.epoch=mailbox?mailbox->Epoch():(offline?1:0);
 context.entity=root.id;context.path=object->GetName();
 if(reason.IsPopulated())Feedback(FeedbackLevel::Warning,"curve.capture"_s,reason,context);
 else FeedbackResolved("curve.capture"_s,context);
 root.curveWarning=reason;root.curveContext=context;
}
// C4D Hair object: locked GenerateHair render strands -> the same CurveDesc payload as splines,
// plus optional per-strand root UV and per-key colour/opacity (Hair Material).
maxon::Result<void> HairGeometry(Root& root,BaseObject* object,Float rootRadius,Float tipRadius,Int32 shape,UInt64 stamp,const BaseContainer& settings)
{
 iferr_scope;
 namespace f=delta::curves;
 Bool needMap=false;
 for(BaseTag* tag=object->GetFirstTag();tag;tag=tag->GetNext())
  if(tag->GetType()==Thairmaterial&&tag->GetDataInstanceRef().GetInt32(HAIRMATERIAL_TAG_USE,HAIRMATERIAL_TAG_USE_ALL)==HAIRMATERIAL_TAG_USE_SELECTION)needMap=true;
 auto* hair=static_cast<HairObject*>(object);
 if(!hair->Lock(document,nullptr,true,0))return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Hair: object lock failed; no stale substitute."_s);
 finally {hair->Unlock();};
 HairInterpolationMap interpolation;
 // With materials: Cinema applies the geometric channels (frizz, kink, curl, clump, bend, wave, length...).
 // Their data comes back with the strands: the assignment and thickness Cinema styled exactly these strands with.
 HairMaterialData* styledBy=nullptr;
 HairGuides* guides=hair->GenerateHair(HAIR_GENERATE_FLAGS_NONE,NOTOK,NOTOK,&styledBy,needMap?&interpolation:nullptr);
 if(!guides&&styledBy)hair->FreeMaterials(styledBy);
 if(!guides)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Hair: GenerateHair returned no strands."_s);
 finally {HairGuides::Free(guides);};
 finally {if(styledBy)hair->FreeMaterials(styledBy);};
 // Colour shaders are sampled only from data initialized for rendering with a render struct.
 InitRenderStruct irs;irs.Init(document);
 HairMaterialData* shadedBy=hair->InitMaterials(irs,document,guides);
 finally {if(shadedBy)hair->FreeMaterials(shadedBy);};
 guides->ToWorld();
 StrandGeometry(root,object,guides,styledBy?styledBy:shadedBy,shadedBy,&interpolation,~object->GetMg(),rootRadius,tipRadius,shape,stamp,settings,String()) iferr_return;
 return maxon::OK;
}
// Shared by Hair and Fur: styled world-space strands -> CurveDesc with the look of the Hair Material tags of `object`.
maxon::Result<void> StrandGeometry(Root& root,BaseObject* object,HairGuides* guides,HairMaterialData* look,HairMaterialData* shade,HairInterpolationMap* map,const Matrix& inverse,
 Float rootRadius,Float tipRadius,Int32 shape,UInt64 stamp,const BaseContainer& settings,const String& remark)
{
 iferr_scope;
 namespace f=delta::curves;
 const Bool wantUv=settings.GetBool(CC_OBJECT_CURVES_ROOT_UV,true),wantColour=settings.GetBool(CC_OBJECT_CURVES_STRAND_COLOR,true);
 const Bool fromMaterial=settings.GetInt32(CC_OBJECT_CURVES_RADIUS_SOURCE,CC_OBJECT_CURVES_RADIUS_HAIR_MATERIAL)==CC_OBJECT_CURVES_RADIUS_HAIR_MATERIAL;
 HairInterpolationMap noMap;HairInterpolationMap& interpolation=map?*map:noMap;
 const Int32 hairs=guides->GetCount(),n=guides->GetGuidePointCount();const Vector* xyz=guides->GetPoints();
 if(hairs<1||n<2||!xyz||hairs>Int32(f::kMaxCurves)||UInt64(hairs)*UInt64(n)>f::kMaxKeys)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Hair: empty or over budget (4194304 strands / 16777216 keys); reduce Render Count/Segments, no truncation."_s);
 // Hairs > Cloning appends whole copies: strand k*base+i is a clone of strand i. Without Set Roots a clone has no
 // root UV (0,0), so it takes the UV, and where Cinema gives it no material also the look, of its source strand.
 const Int32 clones=object->IsInstanceOf(Ohair)?Max(object->GetDataInstanceRef().GetInt32(HAIRSTYLE_HAIR_ROOT_MULTIPLY),0):0;
 const Int32 base=clones>0&&hairs%(clones+1)==0?hairs/(clones+1):hairs;
 const auto origin=[&](Int32 h)->Int32{return h%base;};
 const auto source=[&](HairMaterialData* data,Int32 h)->Int32{return h>=base&&data&&data->GetGuideMaterial(h)==NOTOK?h%base:h;};
 // Per-strand layer index (-1: none) for each property.
 maxon::BaseArray<HairLayer> layers;
 maxon::BaseArray<Int16> thicknessLayer,colourLayer,opacityLayer;
 thicknessLayer.Resize(hairs) iferr_return;colourLayer.Resize(hairs) iferr_return;opacityLayer.Resize(hairs) iferr_return;
 for(Int32 h=0;h<hairs;++h)thicknessLayer[h]=colourLayer[h]=opacityLayer[h]=-1;
 String ignored=remark;
 const auto note=[&](const char* text){if(ignored.IsPopulated())ignored+=", "_s;ignored+=String(text);};
 for(BaseTag* tag=object->GetFirstTag();tag;tag=tag->GetNext()) {
  if(tag->GetType()!=Thairmaterial||layers.GetCount()>=32000)continue;
  const BaseContainer& tagData=tag->GetDataInstanceRef();
  const BaseList2D* link=tagData.GetLink(HAIRMATERIAL_TAG_LINK,static_cast<const BaseDocument*>(document));
  if(!link||link->GetType()!=Mhair)continue;
  const Int32 mode=tagData.GetInt32(HAIRMATERIAL_TAG_USE,HAIRMATERIAL_TAG_USE_ALL);
  const BaseContainer& material=link->GetDataInstanceRef();
  maxon::BaseArray<UChar> member;member.Resize(hairs) iferr_return;
  if(mode==HAIRMATERIAL_TAG_USE_ALL)for(Int32 h=0;h<hairs;++h)member[h]=1;
  else if(mode==HAIRMATERIAL_TAG_USE_PERCENT) {
   const Float percent=Clamp01(tagData.GetFloat(HAIRMATERIAL_TAG_USE_LEVEL,1.0));
   for(Int32 h=0;h<hairs;++h)member[h]=HashUnit(UInt32(h),0x48A1u)<percent?1:0;
   note("Percent assignment is hash-based, not Cinema's random strand choice");
  } else if(mode==HAIRMATERIAL_TAG_USE_SELECTION) {
   BaseList2D* selectionTag=tagData.GetLink(HAIRMATERIAL_TAG_SELECTED_LINK,document);
   AutoAlloc<BaseSelect> selected;
   if(!selectionTag||selectionTag->GetType()!=Thairselection||!selected||!static_cast<HairSelectionTag*>(selectionTag)->GetSelected(selected)||(interpolation.GetHairCount()!=hairs&&interpolation.GetHairCount()!=base)) {
    note("Selection assignment has no readable Hair Selection tag; tag skipped");continue;
   }
   for(Int32 h=0;h<hairs;++h) {
    const HairGuideWeight* weights=interpolation.GetGuides(h<interpolation.GetHairCount()?h:h%base);Int32 best=NOTOK;Float bestWeight=MAXVALUE_FLOAT;
    for(Int32 w=0;w<interpolation.GetWeightCount();++w)if(weights[w].m_Index!=NOTOK&&weights[w].m_Weight<bestWeight){bestWeight=weights[w].m_Weight;best=weights[w].m_Index;}
    member[h]=best!=NOTOK&&selected->IsSelected(best)?1:0;
   }
   note("Selection assignment uses each strand's nearest guide");
  } else {note("Clump/Shader assignment is not supported; tag skipped");continue;}
  HairLayer layer;
  layer.thickness=material.GetBool(HAIRMATERIAL_USE_THICKNESS,true);
  layer.colour=material.GetBool(HAIRMATERIAL_USE_COLOR,true);
  layer.opacity=material.GetBool(HAIRMATERIAL_USE_TRANSPARENCY,false);
  layer.root=material.GetFloat(HAIRMATERIAL_THICKNESS_ROOT);layer.tip=material.GetFloat(HAIRMATERIAL_THICKNESS_TIP);
  layer.brightness=material.GetFloat(HAIRMATERIAL_COLOR_BRIGHTNESS,1.0);
  layer.transparency=Clamp01(material.GetFloat(HAIRMATERIAL_LIGHTING_TRANSPARENCY,0.0));
  if(const SplineData* curve=material.GetCustomDataType<SplineData>(HAIRMATERIAL_THICKNESS_CURVE)) {
   for(Int i=0;i<kLookSamples;++i)layer.curve[i]=maxon::Max(Float(curve->GetPoint(Float(i)/Float(kLookSamples-1)).y),Float(0.0));
   layer.hasCurve=true;
  }
  if(layer.colour&&material.GetCustomDataType<Gradient>(HAIRMATERIAL_COLOR_GRADIENT)){SampleGradient(material,HAIRMATERIAL_COLOR_GRADIENT,layer.colours,nullptr) iferr_return;layer.hasGradient=true;}
  if(layer.opacity&&material.GetCustomDataType<Gradient>(HAIRMATERIAL_LIGHTING_TRANSPARENCY_GRADIENT)){SampleGradient(material,HAIRMATERIAL_LIGHTING_TRANSPARENCY_GRADIENT,nullptr,layer.alpha) iferr_return;layer.hasAlphaGradient=true;}
  if(!look||!shade)for(const Int32 shaderId:{HAIRMATERIAL_THICKNESS_SHADER,HAIRMATERIAL_COLOR_SHADER,HAIRMATERIAL_COLOR_HAIR_ROOTS_SHADER,HAIRMATERIAL_COLOR_HAIR_TIPS_SHADER})
   if(material.GetLink(shaderId,static_cast<const BaseDocument*>(document))){note("Hair Material thickness/colour shaders are ignored");break;}
  layers.Append(layer) iferr_return;
  const Int16 index=Int16(layers.GetCount()-1);
  for(Int32 h=0;h<hairs;++h) {
   if(!member[h])continue;
   if(layer.thickness)thicknessLayer[h]=index;
   if(layer.colour&&layer.hasGradient)colourLayer[h]=index;
   if(layer.opacity)opacityLayer[h]=index;
  }
 }
 if((!look||!shade)&&!layers.IsEmpty())note("Cinema did not provide Hair Material data; thickness and colour are approximated");
 CurveDiagnostic(root,object,ignored);
 maxon::BaseArray<Bool> used;used.Resize(hairs) iferr_return;
 UInt32 count=0;Bool anyColour=false,anyOpacity=false;
 for(Int32 h=0;h<hairs;++h){const Vector* p=xyz+Int64(h)*n;Bool moved=false;
  for(Int32 j=1;j<n&&!moved;++j)moved=(p[j]-p[0]).GetSquaredLength()>0.0;
  used[h]=moved;if(moved){++count;anyColour=anyColour||colourLayer[h]>=0;anyOpacity=anyOpacity||opacityLayer[h]>=0;}}
 if(!count)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Hair: all strands have zero length."_s);
 const Bool colours=wantColour&&(anyColour||anyOpacity);
 const UInt32 attrs=(wantUv?f::kAttrUv:0)|(colours?f::kAttrColor:0);
 const UInt64 keys=UInt64(count)*UInt64(n),size=f::PayloadSize(count,UInt32(keys),attrs);UInt64 total=size;
 for(const auto& other:roots)if(other.active&&other.id!=root.id)total+=other.curveBytes;
 if(total>f::kBudget)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Hair: aggregate 512 MiB capture budget exceeded; no truncation."_s);
 Bytes bytes;bytes.Resize(Int(size)) iferr_return;ClearMem(bytes.GetFirst(),bytes.GetCount());auto* p=bytes.GetFirst();
 delta::W32(p,f::kVersion);delta::W32(p+4,count);delta::W32(p+8,UInt32(keys));delta::W32(p+12,UInt32(shape));delta::W32(p+16,attrs);
 auto* data=p+f::kHeader+count*4;auto* uvBlock=data+keys*16;auto* colourBlock=uvBlock+(wantUv?UInt64(count)*8:0);UInt32 out=0;
 const auto sample=[](const auto* table,Float t,auto& result){ // linear interpolation of a kLookSamples table
  const Float scaled=t*Float(kLookSamples-1);const Int i0=Int(scaled),i1=Min(i0+1,kLookSamples-1);const Float w=scaled-Float(i0);
  result=table[i0]*(1.0-w)+table[i1]*w;};
 for(Int32 h=0;h<hairs;++h){if(!used[h])continue;
  delta::W32(p+f::kHeader+out*4,out*UInt32(n));
  const Int32 strand=source(look,h),shadeStrand=source(shade,h);
  const Int16 tl=thicknessLayer[h],cl=colourLayer[h],ol=opacityLayer[h];
  Float strandRoot=rootRadius,strandTip=tipRadius;
  if(fromMaterial&&tl>=0){strandRoot=layers[tl].root*.5*kScale;strandTip=layers[tl].tip*.5*kScale;}
  Vector rootUv,rootNormal(0,1,0);
  if(colours&&shade){rootUv=guides->GetRootUV(origin(h));const Vector d=xyz[Int64(h)*n+1]-xyz[Int64(h)*n];if(d.GetSquaredLength()>0)rootNormal=d.GetNormalized();}
  for(Int32 j=0;j<n;++j){const UInt32 key=out*UInt32(n)+UInt32(j);const Float t=Float(j)/Float(n-1);
   PutVector(data+key*16,inverse*xyz[Int64(h)*n+j]*kScale);
   Float radius=strandRoot+(strandTip-strandRoot)*t;
   if(fromMaterial&&tl>=0&&look){const Float strandWidth=look->GetThickness(strand,t);if(strandWidth>=0&&strandWidth<1e9)radius=strandWidth*.5*kScale;}
   else if(fromMaterial&&tl>=0&&layers[tl].hasCurve){Float profile;sample(layers[tl].curve,t,profile);radius*=profile;}
   PutFloat(data+key*16+12,radius);
   if(colours) {
    Vector c(1.0);Float opacity=1.0;
    if(cl>=0){
     // Cinema evaluates gradient, variation and shaders; VolumeData may be null here by contract.
     if(shade)c=shade->GetColor(shadeStrand,t,xyz[Int64(h)*n],xyz[Int64(h)*n+j],rootUv,rootNormal,nullptr,RayHitID());
     else{sample(layers[cl].colours,t,c);c*=layers[cl].brightness;}
     if(!(c.x>=0&&c.x<1e6&&c.y>=0&&c.y<1e6&&c.z>=0&&c.z<1e6))c=Vector(0);}
    if(ol>=0){Float g=1.0;if(layers[ol].hasAlphaGradient)sample(layers[ol].alpha,t,g);opacity=Clamp01(1.0-layers[ol].transparency*g);}
    auto* rgba=colourBlock+Int64(key)*16;
    delta::WF(rgba,Float32(Max(c.x,0.0)));delta::WF(rgba+4,Float32(Max(c.y,0.0)));delta::WF(rgba+8,Float32(Max(c.z,0.0)));delta::WF(rgba+12,Float32(opacity));
   }}
  if(wantUv){const Vector uv=guides->GetRootUV(origin(h));delta::WF(uvBlock+Int64(out)*8,Float32(uv.x));delta::WF(uvBlock+Int64(out)*8+4,Float32(uv.y));}
  ++out;}
 return PublishCurve(root,bytes,stamp,nullptr);
}
// ---- Cinema Fur. It exposes no strands, so a hidden Hair object in a scratch document grows them on a copy of
// the evaluated surface: Cinema places the roots and applies the Hair Material. Length variation, Randomize, Comb
// and Density are applied here; their random sequence and the Comb formula are not Cinema's.
static PolygonObject* FurMesh(BaseObject* object,const Matrix& parent,Matrix& world,Int32& meshes,Int depth=0)
{
 if(depth>32)return nullptr;
 const Matrix mine=parent*object->GetMl();
 BaseObject* cache=object->GetDeformCache();if(!cache)cache=object->GetCache();
 PolygonObject* found=nullptr;
 if(cache) {
  for(;cache;cache=cache->GetNext())if(PolygonObject* mesh=FurMesh(cache,mine,world,meshes,depth+1)){if(!found)found=mesh;}
 } else if(object->IsInstanceOf(Opolygon)&&!object->GetBit(BIT_CONTROLOBJECT)&&static_cast<PolygonObject*>(object)->GetPolygonCount()>0) {
  if(!meshes++){world=mine;found=static_cast<PolygonObject*>(object);}
 }
 if(depth>0)for(BaseObject* child=object->GetDown();child;child=child->GetNext())
  if(PolygonObject* mesh=FurMesh(child,mine,world,meshes,depth+1)){if(!found)found=mesh;}
 return found;
}
static BaseTag* SameTag(BaseObject* source,BaseObject* copy,const BaseTag* wanted)
{
 Int32 index=0;
 for(BaseTag* tag=source?source->GetFirstTag():nullptr;tag;tag=tag->GetNext()){if(tag==wanted)break;if(tag->GetType()==wanted->GetType())++index;}
 for(BaseTag* tag=copy->GetFirstTag();tag;tag=tag->GetNext())
  if(tag->GetType()==wanted->GetType()&&!index--)return tag;
 return nullptr;
}
static UInt64 FurStamp(BaseObject* fur,BaseDocument* doc)
{
 const auto mix=[](UInt64 h,UInt64 v){return (h^v)*1099511628211ull;};
 UInt64 h=mix(14695981039346656037ull,UInt64(fur->GetDirty(DIRTYFLAGS::DATA)));
 const Matrix own=fur->GetMg();h=FoldHash(&own,sizeof(own),h);
 BaseList2D* link=fur->GetDataInstanceRef().GetLink(FUR_GENERATOR_LINK,doc);
 BaseObject* source=link&&link->IsInstanceOf(Tbase)?static_cast<BaseTag*>(link)->GetObject():(link&&link->IsInstanceOf(Obase)?static_cast<BaseObject*>(link):nullptr);
 if(source) {
  const Matrix world=source->GetMg();h=FoldHash(&world,sizeof(world),h);
  h=mix(h,UInt64(source->GetDirty(DIRTYFLAGS::DATA|DIRTYFLAGS::CACHE)));
  for(BaseTag* tag=source->GetFirstTag();tag;tag=tag->GetNext())h=mix(h,UInt64(tag->GetDirty(DIRTYFLAGS::DATA|DIRTYFLAGS::SELECT)));
 }
 for(BaseTag* tag=fur->GetFirstTag();tag;tag=tag->GetNext()) {
  if(tag->GetType()!=Thairmaterial)continue;
  h=mix(h,UInt64(tag->GetDirty(DIRTYFLAGS::DATA)));
  if(const BaseList2D* material=tag->GetDataInstanceRef().GetLink(HAIRMATERIAL_TAG_LINK,doc))h=mix(h,UInt64(material->GetDirty(DIRTYFLAGS::DATA)));
 }
 return mix(h,UInt64(doc->GetTime().GetFrame(doc->GetFps())+(1<<30)));
}
maxon::Result<void> FurGeometry(Root& root,BaseObject* fur,Float rootRadius,Float tipRadius,Int32 shape,UInt64 stamp,const BaseContainer& settings)
{
 iferr_scope;
 namespace f=delta::curves;
 const BaseContainer& data=fur->GetDataInstanceRef();
 BaseList2D* link=data.GetLink(FUR_GENERATOR_LINK,document);
 BaseObject* source=link&&link->IsInstanceOf(Tbase)?static_cast<BaseTag*>(link)->GetObject():(link&&link->IsInstanceOf(Obase)?static_cast<BaseObject*>(link):nullptr);
 if(!source)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Fur: no source object is set."_s);
 Matrix world;Int32 meshes=0;
 PolygonObject* mesh=FurMesh(source,source->GetUpMg(),world,meshes);
 if(!mesh)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Fur: the source object has no polygons yet."_s);
 String remark;
 const auto note=[&](const char* text){if(remark.IsPopulated())remark+=", "_s;remark+=String(text);};
 if(meshes>1)note("the source has several meshes, only the first one grows fur");
 const Int32 count=data.GetInt32(FUR_GENERATOR_COUNT,10000),segments=ClampValue(data.GetInt32(FUR_GENERATOR_SEGMENTS,6),Int32(1),Int32(4096));
 const Float length=data.GetFloat(FUR_GENERATOR_LENGTH,20.0),variation=data.GetFloat(FUR_GENERATOR_LENGTH_VAR),randomize=data.GetFloat(FUR_GENERATOR_RANDOMIZE);
 if(count<1||!(length>0)||UInt64(count)>f::kMaxCurves||UInt64(count)*UInt64(segments+1)>f::kMaxKeys)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Fur: zero length or over budget (4194304 strands / 16777216 keys); reduce Count/Segments, no truncation."_s);
 AutoAlloc<BaseDocument> scratch;
 if(!scratch)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 scratch->SetFps(document->GetFps());scratch->SetTime(document->GetTime());
 PolygonObject* surface=static_cast<PolygonObject*>(mesh->GetClone(COPYFLAGS::NO_HIERARCHY|COPYFLAGS::NO_ANIMATION,nullptr));
 if(!surface)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 scratch->InsertObject(surface,nullptr,nullptr);surface->SetMg(world);
 HairObject* hair=HairObject::Alloc();
 if(!hair)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Fur: Cinema Hair is not available."_s);
 scratch->InsertObject(hair,nullptr,nullptr);
 BaseContainer& style=hair->GetDataInstanceRef();
 BaseList2D* grow=surface;
 if(link->IsInstanceOf(Tbase)) {
  BaseTag* selection=SameTag(source,surface,static_cast<BaseTag*>(link));
  if(selection)grow=selection;
  else note("the linked selection is missing on the evaluated mesh, the whole surface grows fur");
 }
 style.SetLink(HAIRSTYLE_LINK,grow);
 style.SetFloat(HAIRSTYLE_LENGTH,length);style.SetInt32(HAIRSTYLE_SEGMENTS,segments);
 style.SetInt32(HAIRSTYLE_HAIR_COUNT,count);style.SetInt32(HAIRSTYLE_HAIR_SEGMENTS,segments+1);
 hair->SetDirty(DIRTYFLAGS::DATA);
 for(BaseTag* tag=fur->GetLastTag();tag;tag=tag->GetPred()) { // InsertTag prepends: reverse keeps the order.
  if(tag->GetType()!=Thairmaterial)continue;
  BaseList2D* material=tag->GetDataInstanceRef().GetLink(HAIRMATERIAL_TAG_LINK,document);
  if(!material||material->GetType()!=Mhair)continue;
  BaseMaterial* copy=static_cast<BaseMaterial*>(material->GetClone(COPYFLAGS::NO_ANIMATION,nullptr));
  BaseTag* look=static_cast<BaseTag*>(tag->GetClone(COPYFLAGS::NO_ANIMATION,nullptr));
  if(!copy||!look){BaseMaterial::Free(copy);BaseTag::Free(look);return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);}
  scratch->InsertMaterial(copy);hair->InsertTag(look);
  look->GetDataInstanceRef().SetLink(HAIRMATERIAL_TAG_LINK,copy);
 }
 if(!scratch->ExecutePasses(nullptr,false,true,true,BUILDFLAGS::NONE))return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Fur: strand evaluation failed."_s);
 if(!hair->Lock(scratch,nullptr,true,0))return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Fur: strand lock failed."_s);
 finally {hair->Unlock();};
 // Maps of the linked vertex map tags, read from the evaluated copy.
 const auto vertexMap=[&](Int32 id,const char* name)->const Float32* {
  BaseList2D* item=data.GetLink(id,document);
  if(!item)return nullptr;
  if(item->IsInstanceOf(Tvertexmap))
   if(BaseTag* tag=SameTag(source,surface,static_cast<BaseTag*>(item)))
    if(static_cast<VertexMapTag*>(tag)->GetDataCount()==surface->GetPointCount())return static_cast<VertexMapTag*>(tag)->GetDataAddressR();
  note(name);return nullptr;
 };
 const Float32* density=vertexMap(FUR_GENERATOR_DENSITY,"Density link is not a readable vertex map");
 const Float32* comb[3]={vertexMap(FUR_GENERATOR_COMB_X,"Comb X link is not a readable vertex map"),
  vertexMap(FUR_GENERATOR_COMB_Y,"Comb Y link is not a readable vertex map"),vertexMap(FUR_GENERATOR_COMB_Z,"Comb Z link is not a readable vertex map")};
 const Bool combed=comb[0]||comb[1]||comb[2],shaped=combed||density||variation>0||randomize>0;
 HairGuides* guides=hair->GenerateHair(HAIR_GENERATE_FLAGS_NO_DYNAMICS|(shaped?HAIR_GENERATE_FLAGS_NO_MATERIAL:0),count,segments+1);
 if(!guides)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Fur: Cinema generated no strands."_s);
 finally {HairGuides::Free(guides);};
 InitRenderStruct irs;irs.Init(scratch);
 HairMaterialData* look=hair->InitMaterials(irs,scratch,guides);
 finally {if(look)hair->FreeMaterials(look);};
 guides->ToWorld();
 const Int32 hairs=guides->GetCount(),n=guides->GetGuidePointCount();Vector* xyz=guides->GetPoints();
 if(shaped&&hairs>0&&n>1&&xyz) {
  HairLibrary library;
  const CPolygon* polygons=surface->GetPolygonR();const Int32 faces=surface->GetPolygonCount();
  for(Int32 h=0;h<hairs;++h) {
   Vector* p=xyz+Int64(h)*n;
   const Vector axis=p[n-1]-p[0];const Float grown=axis.GetLength();
   if(!(grown>0))continue;
   Vector direction=axis/grown;
   Float weights[4]={1,.5,.5,.5}; // density, comb x/y/z: 0.5 is neutral
   if(density||combed) {
    const HairRootData at=guides->GetRoot(h);
    if(at.m_Type==HAIR_ROOT_TYPE_POLY&&at.m_ID>=0&&at.m_ID<faces) {
     const CPolygon& face=polygons[at.m_ID];const Bool quad=face.c!=face.d;
     const auto value=[&](const Float32* map){return library.MixST(at.m_S,at.m_T,Float(map[face.a]),Float(map[face.b]),Float(map[face.c]),Float(map[face.d]),quad);};
     if(density)weights[0]=value(density);
     for(Int32 k=0;k<3;++k)if(comb[k])weights[1+k]=value(comb[k]);
    }
   }
   if(density&&HashUnit(UInt32(h),0x1D37u)>=weights[0]){for(Int32 j=1;j<n;++j)p[j]=p[0];continue;}
   const Float target=Max(length+variation*(HashUnit(UInt32(h),0x7E91u)*2.0-1.0),0.0);
   if(!(target>0)){for(Int32 j=1;j<n;++j)p[j]=p[0];continue;}
   if(randomize>0) {
    const Vector side=Abs(direction.y)<.9?Cross(direction,Vector(0,1,0)).GetNormalized():Cross(direction,Vector(1,0,0)).GetNormalized();
    const Vector other=Cross(direction,side);
    const Float around=HashUnit(UInt32(h),0x5A11u)*PI2,angle=randomize*HashUnit(UInt32(h),0x3C6Bu);
    direction=(direction*Cos(angle)+(side*Cos(around)+other*Sin(around))*Sin(angle)).GetNormalized();
   }
   const Vector bend=combed?world.sqmat*Vector((weights[1]-.5)*2.0,(weights[2]-.5)*2.0,(weights[3]-.5)*2.0):Vector(0);
   const Float step=target/Float(n-1);
   for(Int32 j=1;j<n;++j) {
    Vector d=direction+bend*(Float(j)/Float(n-1));
    const Float size=d.GetLength();
    p[j]=p[j-1]+(size>1e-6?d/size:direction)*step;
   }
  }
  note("length variation, Randomize, Comb and Density are approximated");
  if(look)look->ApplyMaterials(guides);
  else note("the Hair Material shape channels could not be applied");
 }
 return StrandGeometry(root,fur,guides,look,look,nullptr,~fur->GetMg(),rootRadius,tipRadius,shape,stamp,settings,remark);
}
// Splines produced by generators (Cloner, MoSpline, Connect, instances of splines): the
// evaluated cache tree is walked exactly like CacheTree (world = parent * Ml), instance objects
// resolve their reference (single or multi-instance matrices) and every spline leaf contributes
// its SDK line (GetLineObject). One Curves entity per tagged root, open/closed segments kept.
struct LineSet
{
 maxon::BaseArray<Vector> points;       // already in the root's local space
 maxon::BaseArray<Int32> counts;
 maxon::BaseArray<UChar> closed;
 Int visited=0;
};
maxon::Result<void> CollectLineSiblings(BaseObject* first,const Matrix& parent,const Matrix& inverseRoot,LineSet& set,Int depth)
{
 iferr_scope;
 for(BaseObject* object=first;object;object=object->GetNext())CollectLineNode(object,parent,inverseRoot,set,depth) iferr_return;
 return maxon::OK;
}
maxon::Result<void> AppendLine(SplineObject* spline,const Matrix& world,const Matrix& inverseRoot,LineSet& set)
{
 iferr_scope;
 namespace f=delta::curves;
 LineObject* line=spline->GetLineObject(document,1.0,nullptr);
 if(!line)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: SDK line interpolation failed on a generated spline."_s);
 finally {LineObject::Free(line);};
 const Int32 points=line->GetPointCount(),segments=line->GetSegmentCount();const auto* seg=line->GetSegmentR();const auto* xyz=line->GetPointR();
 if(points<2||!xyz||(segments&&!seg))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: empty/invalid generated line data."_s);
 const Int32 count=segments?segments:1;Int32 source=0;
 if(set.counts.GetCount()+count>Int(f::kMaxCurves)||set.points.GetCount()+points>Int(f::kMaxKeys))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: generated splines exceed 4194304 curves / 16777216 keys; no truncation."_s);
 const Matrix toRoot=inverseRoot*world;
 for(Int32 c=0;c<count;++c) {
  const Int32 n=segments?seg[c].cnt:points;
  if(n<2||source+n>points)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: each generated segment needs at least two points."_s);
  set.counts.Append(n) iferr_return;set.closed.Append(UChar(segments?seg[c].closed:spline->IsClosed())) iferr_return;
  for(Int32 j=0;j<n;++j)set.points.Append(toRoot*xyz[source+j]) iferr_return;
  source+=n;
 }
 return maxon::OK;
}
maxon::Result<void> CollectLineNode(BaseObject* object,const Matrix& parent,const Matrix& inverseRoot,LineSet& set,Int depth)
{
 iferr_scope;
 if(depth>64||++set.visited>200000)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: generated hierarchy too deep or too large."_s);
 const Matrix world=parent*object->GetMl();
 BaseObject* cache=object->GetDeformCache();
 if(!cache)cache=object->GetCache();
 if(cache){CollectLineSiblings(cache,world,inverseRoot,set,depth+1) iferr_return;}
 else if(object->IsInstanceOf(Oinstance)) {
  auto* instance=static_cast<InstanceObject*>(object);
  BaseObject* reference=const_cast<BaseObject*>(instance->GetReferenceObject(document));
  if(reference) {
   // An instance places the reference at its own global matrix (index matrices when multi-instance).
   const Matrix referenceLocal=~reference->GetMl();
   if(instance->IsMultiInstance()) {
    const auto* matrices=instance->GetInstanceMatrices();
    if(matrices)for(Int i=0;i<matrices->GetCount();++i)CollectLineNode(reference,(*matrices)[i]*referenceLocal,inverseRoot,set,depth+1) iferr_return;
   } else CollectLineNode(reference,world*referenceLocal,inverseRoot,set,depth+1) iferr_return;
  }
 }
 else if((object->GetInfo()&OBJECT_ISSPLINE)&&!object->GetBit(BIT_CONTROLOBJECT)) {
  if(SplineObject* spline=object->GetRealSpline())AppendLine(spline,world,inverseRoot,set) iferr_return;
 }
 if(object->GetDown())CollectLineSiblings(object->GetDown(),world,inverseRoot,set,depth+1) iferr_return;
 return maxon::OK;
}
maxon::Result<void> GeneratorLines(Root& root,BaseObject* object,Float rootRadius,Float tipRadius,Int32 shape,UInt64 stamp)
{
 iferr_scope;
 namespace f=delta::curves;
 BaseObject* cache=object->GetDeformCache();
 if(!cache)cache=object->GetCache();
 if(!cache)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: generator cache is not ready; no stale substitute."_s);
 LineSet set;
 CollectLineSiblings(cache,object->GetMg(),~object->GetMg(),set,0) iferr_return;
 if(set.counts.IsEmpty())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: the generator produced no splines (enable Curves only on spline generators / Cloner of splines)."_s);
 UInt64 keys=0;
 for(Int c=0;c<set.counts.GetCount();++c)keys+=UInt64(set.counts[c])+(set.closed[c]?1:0);
 if(keys>f::kMaxKeys)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: key budget exceeded; no truncation."_s);
 const UInt32 count=UInt32(set.counts.GetCount());
 const UInt64 size=f::PayloadSize(count,UInt32(keys),0);UInt64 total=size;
 for(const auto& other:roots)if(other.active&&other.id!=root.id)total+=other.curveBytes;
 if(total>f::kBudget)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: aggregate 512 MiB capture budget exceeded; no truncation."_s);
 Bytes bytes;bytes.Resize(Int(size)) iferr_return;ClearMem(bytes.GetFirst(),bytes.GetCount());auto* p=bytes.GetFirst();
 delta::W32(p,f::kVersion);delta::W32(p+4,count);delta::W32(p+8,UInt32(keys));delta::W32(p+12,UInt32(shape));
 auto* data=p+f::kHeader+count*4;UInt32 key=0;Int source=0;
 for(UInt32 c=0;c<count;++c) {
  const UInt32 n=UInt32(set.counts[c]);const Bool closed=set.closed[c]!=0;
  delta::W32(p+f::kHeader+c*4,key);
  for(UInt32 j=0;j<n+(closed?1u:0u);++j,++key) {
   PutVector(data+key*16,set.points[source+(j==n?0:j)]*kScale);
   PutFloat(data+key*16+12,closed?rootRadius:rootRadius+(tipRadius-rootRadius)*Float(j)/Float(n-1));
  }
  source+=n;
 }
 return PublishCurve(root,bytes,stamp,nullptr);
}
maxon::Result<void> CurveFields(Root& root,BaseObject* object,const Inherited& inheritance,Bool force)
{
 iferr_scope;
 namespace f=delta::curves;
 const auto* tag=object->GetTag(kCinecyclesObjectTagId);
 // Hair and Fur exist only to be rendered: they need no tag, and an enabled tag only refines them.
 const Bool strands=object->IsInstanceOf(Ohair)||object->IsInstanceOf(Ofur);
 const BaseContainer defaults;
 if(tag&&!tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED,true)&&strands)tag=nullptr;
 if(!strands&&(!tag||!tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED,true)||!tag->GetDataInstanceRef().GetBool(CC_OBJECT_CURVES_ENABLED)))
  return RetireCurve(root);
 if(!GeIsMainThreadAndNoDrawThread())return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Curve data capture requires main/noDraw."_s);
 const BaseContainer& settings=tag?tag->GetDataInstanceRef():defaults;
 const Float rootRadius=settings.GetFloat(CC_OBJECT_CURVES_ROOT,.1)*kScale,tipRadius=settings.GetFloat(CC_OBJECT_CURVES_TIP,.1)*kScale;
 const Int32 shape=settings.GetInt32(CC_OBJECT_CURVES_SHAPE,2);
 if(!(rootRadius>=0&&rootRadius<=1e6&&tipRadius>=0&&tipRadius<=1e6&&(rootRadius>0||tipRadius>0))||shape<0||shape>2)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: invalid radius/shape."_s);
 // Cinema never gives strands the material of a parent: only a texture tag on the Hair/Fur object itself.
 BaseMaterial* assigned=inheritance.material;
 if(strands) {
  assigned=nullptr;
  for(BaseTag* own=object->GetFirstTag();own&&!assigned;own=own->GetNext())
   if(own->IsInstanceOf(Ttexture)&&!lux::Text(*own,TEXTURETAG_RESTRICTION).IsPopulated())assigned=static_cast<TextureTag*>(own)->GetMaterial();
 }
 const UInt64 material=MaterialId(assigned) iferr_return;
 const Bool isHair=object->IsInstanceOf(Ohair),isFur=object->IsInstanceOf(Ofur),isSpline=!strands&&(object->GetInfo()&OBJECT_ISSPLINE)!=0,isGenerator=!strands&&!isSpline; // Ohair also reports OBJECT_ISSPLINE
 BaseObject* evaluated=isSpline?object->GetDeformCache():nullptr;
 root.curveLocal=evaluated?evaluated->GetMl():Matrix();
 UChar checkedMatrix[48];PutMatrix(checkedMatrix,object->GetMg()*root.curveLocal);
 if(!delta::ValidScalar({root.id,delta::Object,1},checkedMatrix,48))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: invalid transform before geometry publication."_s);
 SplineObject* spline=nullptr;UInt64 stamp=0;
 if(isHair) {
  // Regenerated per frame/dirty change; the main/noDraw gate above keeps Draw out.
  BaseObject* source=nullptr;
  static_cast<HairObject*>(object)->GetRootObject(&source,nullptr,nullptr);
  stamp=UInt64(object->GetDirty(DIRTYFLAGS::DATA))|(UInt64(object->GetDirty(DIRTYFLAGS::CACHE))<<32);
  if(source)stamp=stamp*1099511628211ull^UInt64(source->GetDirty(DIRTYFLAGS::DATA))^(UInt64(source->GetDirty(DIRTYFLAGS::CACHE))<<20);
  for(BaseTag* hairTag=object->GetFirstTag();hairTag;hairTag=hairTag->GetNext()) { // Hair Material edits change thickness/colour
   if(hairTag->GetType()!=Thairmaterial)continue;
   stamp=stamp*1099511628211ull^UInt64(hairTag->GetDirty(DIRTYFLAGS::DATA));
   if(const BaseList2D* hairMaterial=hairTag->GetDataInstanceRef().GetLink(HAIRMATERIAL_TAG_LINK,static_cast<const BaseDocument*>(document)))stamp=stamp*1099511628211ull^UInt64(hairMaterial->GetDirty(DIRTYFLAGS::DATA));
  }
  stamp=stamp*1099511628211ull^UInt64(document->GetTime().GetFrame(document->GetFps())+(1<<30));
  if(force||!root.curveOn||root.curveStamp!=stamp||root.cacheDirty!=object->GetDirty(DIRTYFLAGS::CACHE)) {
   iferr(HairGeometry(root,object,rootRadius,tipRadius,shape,stamp,settings)) {
    // Hair renders without a tag: an unusable object must not stop the render of the scene.
    const String reason=String("Hair is not rendered: ")+String(err.ToString());
    if(root.curveOn){RetireCurve(root) iferr_return;} // Only once: a repeated failure keeps its warning.
    CurveDiagnostic(root,object,reason);
    return maxon::OK;
   }
  }
 } else if(isFur) {
  stamp=FurStamp(object,document);
  if(tag)stamp=stamp*1099511628211ull^UInt64(tag->GetDirty(DIRTYFLAGS::DATA));
  if(force||!root.curveOn||root.curveStamp!=stamp) {
   iferr(FurGeometry(root,object,rootRadius,tipRadius,shape,stamp,settings)) {
    // An unusable Fur object must not stop the render of the scene.
    const String reason=String("Fur is not rendered: ")+String(err.ToString());
    if(root.curveOn){RetireCurve(root) iferr_return;} // Only once: a repeated failure keeps its warning.
    CurveDiagnostic(root,object,reason);
    return maxon::OK;
   }
  }
 } else if(isGenerator) {
  // Cloner/MoSpline/instances: cache rebuilds bump the owner CACHE stamp; time covers effector/animation drift.
  stamp=UInt64(object->GetDirty(DIRTYFLAGS::DATA))|(UInt64(object->GetDirty(DIRTYFLAGS::CACHE))<<32);
  stamp=stamp*1099511628211ull^UInt64(document->GetTime().GetFrame(document->GetFps())+(1<<30));
  if(force||!root.curveOn||root.curveStamp!=stamp||root.cacheDirty!=object->GetDirty(DIRTYFLAGS::CACHE))
   GeneratorLines(root,object,rootRadius,tipRadius,shape,stamp) iferr_return;
 } else {
  spline=(evaluated?evaluated:object)->GetRealSpline();
  if(!spline)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: evaluated spline is not ready; no undeformed substitute."_s);
  stamp=UInt64(spline->GetDirty(DIRTYFLAGS::DATA))|(UInt64(spline->GetDirty(DIRTYFLAGS::CACHE))<<32);
 }
 if(isSpline&&(force||!root.curveOn||root.curveIdentity!=spline||root.curveStamp!=stamp||root.cacheDirty!=object->GetDirty(DIRTYFLAGS::CACHE))) {
  LineObject* line=spline->GetLineObject(document,1.0,nullptr);
  if(!line)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: SDK line interpolation failed."_s);
  finally {LineObject::Free(line);};
  const Int32 points=line->GetPointCount(),segments=line->GetSegmentCount();const auto* seg=line->GetSegmentR();const auto* xyz=line->GetPointR();
  if(points<2||points>Int32(f::kMaxKeys)||segments<0||segments>Int32(f::kMaxCurves)||!xyz||(segments&&!seg))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: empty/oversized/invalid line data."_s);
  const UInt32 count=segments?UInt32(segments):1;UInt64 keys=0,consumed=0;
  for(UInt32 c=0;c<count;++c){const Int32 n=segments?seg[c].cnt:points;const Bool closed=segments?seg[c].closed:spline->IsClosed();
   if(n<2)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: each segment needs at least two points."_s);
   keys+=UInt64(n)+(closed?1:0);consumed+=UInt64(n);}
  if(consumed!=UInt64(points)||keys>f::kMaxKeys)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: invalid segment domain or key budget."_s);
  const UInt64 size=f::kHeader+count*4+keys*16;UInt64 total=size;
  for(const auto& other:roots)if(other.active&&other.id!=root.id)total+=other.curveBytes;
  if(total>f::kBudget)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: aggregate 512 MiB capture budget exceeded; no truncation."_s);
  Bytes bytes;bytes.Resize(Int(size)) iferr_return;ClearMem(bytes.GetFirst(),bytes.GetCount());auto* p=bytes.GetFirst();
  delta::W32(p,f::kVersion);delta::W32(p+4,count);delta::W32(p+8,UInt32(keys));delta::W32(p+12,UInt32(shape));
  auto* data=p+f::kHeader+count*4;UInt32 key=0,source=0;
  for(UInt32 c=0;c<count;++c) {
   const UInt32 n=segments?UInt32(seg[c].cnt):UInt32(points);const Bool closed=segments?seg[c].closed:spline->IsClosed();
   delta::W32(p+f::kHeader+c*4,key);
   for(UInt32 j=0;j<n+(closed?1u:0u);++j,++key) {
    PutVector(data+key*16,xyz[source+(j==n?0:j)]*kScale);
    PutFloat(data+key*16+12,closed?rootRadius:rootRadius+(tipRadius-rootRadius)*Float(j)/Float(n-1));
   }
   source+=n;
  }
  PublishCurve(root,bytes,stamp,spline) iferr_return;
 }
 UChar binding[8];delta::W64(binding,material);Add({root.id,delta::Curves,f::Material},binding,8) iferr_return;
 CurveObjectFields(root,object,inheritance) iferr_return;
 Word(delta::Curves,root.id,0,1) iferr_return;root.curveKnown=true;root.curveOn=true;root.curveMaterial=material;
 return maxon::OK;
}
