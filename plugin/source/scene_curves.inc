// SPDX-License-Identifier: GPL-3.0-or-later
// Inside IncrementalScene. SDK spline interpolation, owned portable snapshot.
maxon::Result<void> RetireCurve(Root& root)
{
 iferr_scope;
 if(root.curveKnown){Word(delta::Curves,root.id,0,0) iferr_return;}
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
 return Add({root.id,delta::Curves,delta::curves::Properties},props,16);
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
 BaseObject* evaluated=object->GetDeformCache();
 root.curveLocal=evaluated?evaluated->GetMl():Matrix();
 UChar checkedMatrix[48];PutMatrix(checkedMatrix,object->GetMg()*root.curveLocal);
 if(!delta::ValidScalar({root.id,delta::Object,1},checkedMatrix,48))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: invalid transform before geometry publication."_s);
 auto* spline=(evaluated?evaluated:object)->GetRealSpline();
 if(!spline)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: evaluated spline is not ready; no undeformed substitute."_s);
 const UInt64 stamp=UInt64(spline->GetDirty(DIRTYFLAGS::DATA))|(UInt64(spline->GetDirty(DIRTYFLAGS::CACHE))<<32);
 if(force||!root.curveOn||root.curveIdentity!=spline||root.curveStamp!=stamp||root.cacheDirty!=object->GetDirty(DIRTYFLAGS::CACHE)) {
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
  if(!f::Valid(p,UInt32(size)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Curves: nonfinite/degenerate geometry or invalid radii."_s);
  const UInt64 hash=delta::Hash(p,UInt32(size));
  if(!root.curveOn||hash!=root.curveHash){Add({root.id,delta::Curves,f::Geometry},p,bytes.GetCount()) iferr_return;root.curveHash=hash;}
  root.curveBytes=size;root.curveStamp=stamp;root.curveIdentity=spline;
 }
 UChar binding[8];delta::W64(binding,material);Add({root.id,delta::Curves,f::Material},binding,8) iferr_return;
 CurveObjectFields(root,object,inheritance) iferr_return;
 Word(delta::Curves,root.id,0,1) iferr_return;root.curveKnown=true;root.curveOn=true;root.curveMaterial=material;
 return maxon::OK;
}
