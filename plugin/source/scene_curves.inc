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
// Splines and Hair always enter the curve path (the tag decides ON/OFF). A generator (Cloner,
// MoSpline, Connect, instance sources...) enters only when its Cyclex Object Tag enables Curves.
static Bool CurveSource(const BaseObject* object)
{
 if(!object)return false;
 if(object->IsInstanceOf(Ofur))return false; // Fur strands are built only by Cinema's Hair renderer; no SDK access
 if((object->GetInfo()&OBJECT_ISSPLINE)||object->IsInstanceOf(Ohair))return true;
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
 const UInt64 hash=delta::Hash(bytes.GetFirst(),size);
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
 const Bool wantUv=settings.GetBool(CC_OBJECT_CURVES_ROOT_UV,true),wantColour=settings.GetBool(CC_OBJECT_CURVES_STRAND_COLOR,true);
 const Bool fromMaterial=settings.GetInt32(CC_OBJECT_CURVES_RADIUS_SOURCE,CC_OBJECT_CURVES_RADIUS_HAIR_MATERIAL)==CC_OBJECT_CURVES_RADIUS_HAIR_MATERIAL;
 Bool needMap=false;
 for(BaseTag* tag=object->GetFirstTag();tag;tag=tag->GetNext())
  if(tag->GetType()==Thairmaterial&&tag->GetDataInstanceRef().GetInt32(HAIRMATERIAL_TAG_USE,HAIRMATERIAL_TAG_USE_ALL)==HAIRMATERIAL_TAG_USE_SELECTION)needMap=true;
 auto* hair=static_cast<HairObject*>(object);
 if(!hair->Lock(document,nullptr,true,0))return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Hair: object lock failed; no stale substitute."_s);
 finally {hair->Unlock();};
 HairInterpolationMap interpolation;
 HairGuides* guides=hair->GenerateHair(HAIR_GENERATE_FLAGS_NO_MATERIAL,NOTOK,NOTOK,nullptr,needMap?&interpolation:nullptr);
 if(!guides)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Hair: GenerateHair returned no strands."_s);
 finally {HairGuides::Free(guides);};
 guides->ToWorld();
 const Int32 hairs=guides->GetCount(),n=guides->GetGuidePointCount();const Vector* xyz=guides->GetPoints();
 if(hairs<1||n<2||!xyz||hairs>Int32(f::kMaxCurves)||UInt64(hairs)*UInt64(n)>f::kMaxKeys)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Hair: empty or over budget (262144 strands / 1048576 keys); reduce Render Count/Segments, no truncation."_s);
 // Per-strand layer index (-1: none) for each property.
 maxon::BaseArray<HairLayer> layers;
 maxon::BaseArray<Int16> thicknessLayer,colourLayer,opacityLayer;
 thicknessLayer.Resize(hairs) iferr_return;colourLayer.Resize(hairs) iferr_return;opacityLayer.Resize(hairs) iferr_return;
 for(Int32 h=0;h<hairs;++h)thicknessLayer[h]=colourLayer[h]=opacityLayer[h]=-1;
 String ignored;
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
   if(!selectionTag||selectionTag->GetType()!=Thairselection||!selected||!static_cast<HairSelectionTag*>(selectionTag)->GetSelected(selected)||interpolation.GetHairCount()!=hairs) {
    note("Selection assignment has no readable Hair Selection tag; tag skipped");continue;
   }
   for(Int32 h=0;h<hairs;++h) {
    const HairGuideWeight* weights=interpolation.GetGuides(h);Int32 best=NOTOK;Float bestWeight=MAXVALUE_FLOAT;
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
  for(const Int32 shaderId:{HAIRMATERIAL_THICKNESS_SHADER,HAIRMATERIAL_COLOR_SHADER,HAIRMATERIAL_COLOR_HAIR_ROOTS_SHADER,HAIRMATERIAL_COLOR_HAIR_TIPS_SHADER})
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
 CurveDiagnostic(root,object,ignored);
 const Matrix inverse=~object->GetMg();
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
 if(total>f::kBudget)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Hair: aggregate 64 MiB capture budget exceeded; no truncation."_s);
 Bytes bytes;bytes.Resize(Int(size)) iferr_return;ClearMem(bytes.GetFirst(),bytes.GetCount());auto* p=bytes.GetFirst();
 delta::W32(p,f::kVersion);delta::W32(p+4,count);delta::W32(p+8,UInt32(keys));delta::W32(p+12,UInt32(shape));delta::W32(p+16,attrs);
 auto* data=p+f::kHeader+count*4;auto* uvBlock=data+keys*16;auto* colourBlock=uvBlock+(wantUv?UInt64(count)*8:0);UInt32 out=0;
 const auto sample=[](const auto* table,Float t,auto& result){ // linear interpolation of a kLookSamples table
  const Float scaled=t*Float(kLookSamples-1);const Int i0=Int(scaled),i1=Min(i0+1,kLookSamples-1);const Float w=scaled-Float(i0);
  result=table[i0]*(1.0-w)+table[i1]*w;};
 for(Int32 h=0;h<hairs;++h){if(!used[h])continue;
  delta::W32(p+f::kHeader+out*4,out*UInt32(n));
  const Int16 tl=thicknessLayer[h],cl=colourLayer[h],ol=opacityLayer[h];
  Float strandRoot=rootRadius,strandTip=tipRadius;
  if(fromMaterial&&tl>=0){strandRoot=layers[tl].root*.5*kScale;strandTip=layers[tl].tip*.5*kScale;}
  for(Int32 j=0;j<n;++j){const UInt32 key=out*UInt32(n)+UInt32(j);const Float t=Float(j)/Float(n-1);
   PutVector(data+key*16,inverse*xyz[Int64(h)*n+j]*kScale);
   Float radius=strandRoot+(strandTip-strandRoot)*t;
   if(fromMaterial&&tl>=0&&layers[tl].hasCurve){Float profile;sample(layers[tl].curve,t,profile);radius*=profile;}
   PutFloat(data+key*16+12,radius);
   if(colours) {
    Vector c(1.0);Float opacity=1.0;
    if(cl>=0){sample(layers[cl].colours,t,c);c*=layers[cl].brightness;}
    if(ol>=0){Float g=1.0;if(layers[ol].hasAlphaGradient)sample(layers[ol].alpha,t,g);opacity=Clamp01(1.0-layers[ol].transparency*g);}
    auto* rgba=colourBlock+Int64(key)*16;
    delta::WF(rgba,Float32(Max(c.x,0.0)));delta::WF(rgba+4,Float32(Max(c.y,0.0)));delta::WF(rgba+8,Float32(Max(c.z,0.0)));delta::WF(rgba+12,Float32(opacity));
   }}
  if(wantUv){const Vector uv=guides->GetRootUV(h);delta::WF(uvBlock+Int64(out)*8,Float32(uv.x));delta::WF(uvBlock+Int64(out)*8+4,Float32(uv.y));}
  ++out;}
 return PublishCurve(root,bytes,stamp,nullptr);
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
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: generated splines exceed 262144 curves / 1048576 keys; no truncation."_s);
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
 if(total>f::kBudget)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: aggregate 64 MiB capture budget exceeded; no truncation."_s);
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
 if(!tag||!tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED,true)||!tag->GetDataInstanceRef().GetBool(CC_OBJECT_CURVES_ENABLED))
  return RetireCurve(root);
 if(!GeIsMainThreadAndNoDrawThread())return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Curve data capture requires main/noDraw."_s);
 const auto& settings=tag->GetDataInstanceRef();
 const Float rootRadius=settings.GetFloat(CC_OBJECT_CURVES_ROOT,.1)*kScale,tipRadius=settings.GetFloat(CC_OBJECT_CURVES_TIP,.1)*kScale;
 const Int32 shape=settings.GetInt32(CC_OBJECT_CURVES_SHAPE,2);
 if(!(rootRadius>=0&&rootRadius<=1e6&&tipRadius>=0&&tipRadius<=1e6&&(rootRadius>0||tipRadius>0))||shape<0||shape>2)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: invalid radius/shape."_s);
 const UInt64 material=MaterialId(inheritance.material) iferr_return;
 const Bool isHair=object->IsInstanceOf(Ohair),isSpline=!isHair&&(object->GetInfo()&OBJECT_ISSPLINE)!=0,isGenerator=!isHair&&!isSpline; // Ohair also reports OBJECT_ISSPLINE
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
   if(const BaseList2D* material=hairTag->GetDataInstanceRef().GetLink(HAIRMATERIAL_TAG_LINK,static_cast<const BaseDocument*>(document)))stamp=stamp*1099511628211ull^UInt64(material->GetDirty(DIRTYFLAGS::DATA));
  }
  stamp=stamp*1099511628211ull^UInt64(document->GetTime().GetFrame(document->GetFps())+(1<<30));
  if(force||!root.curveOn||root.curveStamp!=stamp||root.cacheDirty!=object->GetDirty(DIRTYFLAGS::CACHE))
   HairGeometry(root,object,rootRadius,tipRadius,shape,stamp,settings) iferr_return;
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
  if(total>f::kBudget)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: aggregate 64 MiB capture budget exceeded; no truncation."_s);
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
