// SPDX-License-Identifier: GPL-3.0-or-later
// Inside IncrementalScene. V2 volume grids: evaluated Cinema VolumeObjects -> NanoVDB copies
// (maxon::VolumeToolsInterface::GetNanoVDBCopy) -> one VolumeDesc entity per source object.
// No own voxelizer, sampler or simulation; Draw never reaches this (main/noDraw gate).
maxon::Result<void> RetireVolume(Root& root)
{
 iferr_scope;
 if(root.volumeKnown){Word(delta::Volumes,root.id,0,0) iferr_return;}
 if(root.volumeWarning.IsPopulated()&&!referenceOnly)FeedbackResolved("volume.capture"_s,root.volumeContext);
 root.volumeWarning=String();
 root.volumeOn=false;root.volumeBytes=0;root.volumeHash=0;root.volumeMaterial=0;root.volumeStamp=0;return maxon::OK;
}
// Objects whose evaluated result is a set of volume grids. Inputs consumed by a generator parent (for
// example a Volume Builder under a Volume Mesher) keep the mesh route.
static Bool VolumeSource(const BaseObject* object)
{
 if(!object)return false;
 // Cinema sets BIT_CONTROLOBJECT on a top-level Volume Builder too (verified via MCP), so the bit alone
 // does not mean "consumed". Only an input under a generator parent (e.g. Volume Mesher) keeps the mesh route.
 const BaseObject* parent=object->GetUp();
 if(object->GetBit(BIT_CONTROLOBJECT)&&parent&&(parent->GetInfo()&OBJECT_GENERATOR))return false;
 return object->IsInstanceOf(Ovolume)||object->IsInstanceOf(Ovolumeset)||object->IsInstanceOf(Ovolumebuilder)||
  object->IsInstanceOf(Ovolumeloader)||object->IsInstanceOf(Ovolumefilter)||object->IsInstanceOf(Opyro);
}
void VolumeDiagnostic(Root& root,BaseObject* object,const String& reason)
{
 if(referenceOnly||reason==root.volumeWarning)return;
 FeedbackContext context;
 context.document=document->GetDocumentName().GetString();
 context.epoch=mailbox?mailbox->Epoch():(offline?1:0);
 context.entity=root.id;context.path=object->GetName();
 if(reason.IsPopulated())Feedback(FeedbackLevel::Warning,"volume.capture"_s,reason,context);
 else FeedbackResolved("volume.capture"_s,context);
 root.volumeWarning=reason;root.volumeContext=context;
}
struct VolumeGridRef { const VolumeObject* object=nullptr;Matrix world; };
// A Volume Set (Pyro Output's render result, Volume Set object) keeps its grids inside, not as children.
maxon::Result<void> AppendVolumeSet(const BaseObject* object,const Matrix& world,maxon::BaseArray<VolumeGridRef>& found)
{
 iferr_scope;
 const auto* set=static_cast<const VolumeSet*>(object);
 for(Int32 i=0;i<4096;++i) {
  const VolumeObject* volume=set->GetVolumeAtIndex(i);
  if(!volume)break;
  if(!set->GetActiveAtIndex(i))continue;
  VolumeGridRef ref;ref.object=volume;ref.world=world*volume->GetMl();found.Append(ref) iferr_return;
 }
 return maxon::OK;
}
// Same matrix rule as CacheTree: world = parent * Ml through the evaluated cache.
maxon::Result<void> CollectVolumes(BaseObject* first,const Matrix& parent,maxon::BaseArray<VolumeGridRef>& found,Int depth)
{
 iferr_scope;
 if(depth>32)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Volume: cache hierarchy deeper than 32 levels."_s);
 for(BaseObject* object=first;object;object=object->GetNext()) {
  const Matrix world=parent*object->GetMl();
  if(object->IsInstanceOf(Ovolume)){VolumeGridRef ref;ref.object=static_cast<const VolumeObject*>(object);ref.world=world;found.Append(ref) iferr_return;}
  if(object->IsInstanceOf(Ovolumeset)){AppendVolumeSet(object,world,found) iferr_return;}
  BaseObject* cache=object->GetDeformCache();if(!cache)cache=object->GetCache();
  if(cache){CollectVolumes(cache,world,found,depth+1) iferr_return;}
  if(object->GetDown()){CollectVolumes(object->GetDown(),world,found,depth+1) iferr_return;}
 }
 return maxon::OK;
}
maxon::Result<void> VolumeGrids(Root& root,BaseObject* object,UInt64 stamp,Bool fullPrecision)
{
 iferr_scope;
 namespace f=delta::volumes;
 maxon::BaseArray<VolumeGridRef> found;
 const Matrix rootWorld=object->GetMg();
 // Pyro Output channels set to "On (Export)" build the Volume Set only for renderers
 // (BUILDFLAGS::EXTERNALRENDERER); the editor cache the IPR sees is then an empty Null. A render-mode
 // document copy would duplicate the GPU simulation (VRAM exhaustion, verified 2026-11-13), so the IPR
 // switches those channels to "On" once: the final render is identical, the editor gets the grids.
 BaseObject* source=object;
 const BaseObject* liveCache=object->GetCache();
 if(!offline&&object->IsInstanceOf(Opyro)&&!(liveCache&&liveCache->IsInstanceOf(Ovolumeset))) {
  String switched;
  for(const Int32 channel:{PYRO_OBJECT_DENSITY,PYRO_OBJECT_COLOR,PYRO_OBJECT_FUEL,PYRO_OBJECT_TEMPERATURE,PYRO_OBJECT_VELOCITY}) {
   GeData value;const DescID id=CreateDescID(DescLevel(channel));
   if(object->GetParameter(id,value,DESCFLAGS_GET::NONE)&&value.GetType()==DA_LONG&&value.GetInt32()==PYRO_OBJECT_CHANNEL_ONEXPORT) {
    object->SetParameter(id,GeData(Int32(PYRO_OBJECT_CHANNEL_ON)),DESCFLAGS_SET::NONE);
    if(switched.IsPopulated())switched+=", "_s;
    switched+=channel==PYRO_OBJECT_DENSITY?"Density"_s:channel==PYRO_OBJECT_COLOR?"Color"_s:channel==PYRO_OBJECT_FUEL?"Fuel"_s:channel==PYRO_OBJECT_TEMPERATURE?"Temperature"_s:"Velocity"_s;
   }
  }
  if(switched.IsPopulated()&&!referenceOnly) {
   object->Message(MSG_UPDATE);
   FeedbackContext context;context.document=document->GetDocumentName().GetString();
   context.epoch=mailbox?mailbox->Epoch():0;context.entity=root.id;context.path=object->GetName();
   Feedback(FeedbackLevel::Info,"volume.pyro_channels"_s,String("Pyro Output channels switched from On (Export) to On so the IPR can read the grids (final render unchanged): ")+switched,context);
  }
 }
 if(object->IsInstanceOf(Ovolume)){VolumeGridRef ref;ref.object=static_cast<const VolumeObject*>(object);ref.world=rootWorld;found.Append(ref) iferr_return;}
 else if(object->IsInstanceOf(Ovolumeset)){AppendVolumeSet(object,rootWorld,found) iferr_return;}
 else {
  BaseObject* cache=source->GetDeformCache();if(!cache)cache=source->GetCache();
  // Cache children carry Ml relative to the generator, so the parent matrix is the root itself.
  if(cache){CollectVolumes(cache,rootWorld,found,0) iferr_return;}
 }
 const Matrix inverseRoot=~rootWorld;
 UInt64 budget=f::kBudget;
 for(const auto& other:roots)if(other.active&&other.id!=root.id){if(other.volumeBytes>=budget)budget=0;else budget-=other.volumeBytes;}
 Bytes bytes;bytes.Resize(f::kHeader) iferr_return;ClearMem(bytes.GetFirst(),bytes.GetCount());
 String skipped;UInt32 count=0;
 auto skip=[&](const String& name,const String& why){if(skipped.IsPopulated())skipped+=String("; ");skipped+=String("'");skipped+=name;skipped+=String("' ");skipped+=why;};
 for(const auto& ref:found) {
  const maxon::VolumeInterface* grid=ref.object->GetVolume();
  if(!grid||!grid->HasGrid())continue;
  String name(grid->GetGridName());if(name.IsEmpty())name=String("grid")+String(String::UIntToString(UInt32(count)));
  if(grid->GetGridClass()==maxon::GRIDCLASS::SDF){skip(name,"is an SDF (level set): set Volume Builder type to Fog, or use a Volume Mesher for a surface"_s);continue;}
  const maxon::GRIDTYPE type=grid->GetGridType();
  const Bool vector=type==maxon::GRIDTYPE::VECTOR32||type==maxon::GRIDTYPE::VECTOR64;
  if(!vector&&type!=maxon::GRIDTYPE::FLOAT&&type!=maxon::GRIDTYPE::DOUBLE){skip(name,"has a grid type Cycles cannot render (only float/vector)"_s);continue;}
  if(count>=f::kMaxGrids){skip(name,"exceeds 64 grids per object"_s);continue;}
  // Grid name as UTF-8, 1..39 bytes, printable and unique in this entity.
  maxon::BaseArray<Char> utf8=static_cast<const maxon::String&>(name).GetCString() iferr_return; // maxon default encoder: UTF-8
  UChar label[f::kNameBytes]{};Int length=0;
  for(Int i=0;i<utf8.GetCount()&&utf8[i]&&length<Int(f::kNameBytes)-1;++i)if(UChar(utf8[i])>=0x20&&UChar(utf8[i])!=0x7f)label[length++]=UChar(utf8[i]);
  if(!length){skip(name,"has no usable grid name"_s);continue;}
  Bool duplicate=false;
  for(UInt64 at=f::kHeader;at<UInt64(bytes.GetCount());at+=f::kRecord+delta::R32(bytes.GetFirst()+at))
   duplicate=duplicate||!memcmp(bytes.GetFirst()+at+88,label,f::kNameBytes);
  if(duplicate){skip(name,"repeats a grid name of this object"_s);continue;}
  const maxon::Volume volume(grid);
  // Vectors are only available as Float; scalars as FP16, the precision Cycles keeps on the device.
  const maxon::BaseArray<UInt32> nano=maxon::VolumeToolsInterface::GetNanoVDBCopy(volume,(vector||fullPrecision)?maxon::NANOVDBPRECISION::FLOAT:maxon::NANOVDBPRECISION::FP16) iferr_return;
  const UInt64 nanoBytes=UInt64(nano.GetCount())*4;
  if(nanoBytes<f::kMinGridBytes||memcmp(nano.GetFirst(),"NanoVDB",7)){skip(name,"did not convert to NanoVDB"_s);continue;}
  const Int at=bytes.GetCount();
  if(UInt64(at)+f::kRecord+nanoBytes>budget)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Volume: grids exceed the 256 MiB volume budget (all volume objects together); no truncation. Increase voxel size."_s);
  bytes.Resize(at+f::kRecord+Int(nanoBytes)) iferr_return;
  UChar* r=bytes.GetFirst()+at;ClearMem(r,f::kRecord);
  delta::W32(r,UInt32(nanoBytes));delta::W32(r+4,vector?3:1);
  PutMatrix(r+16,grid->IsInWorldSpace()?inverseRoot:inverseRoot*ref.world);
  // GetWorldBoundingBox reports voxel index coordinates (verified via MCP: -30..30 for a 3 cm grid), so
  // its corners go through the grid transform to give the world box the worker compares NanoVDB against.
  const auto& box=grid->GetWorldBoundingBox();const Matrix gridMatrix=grid->GetGridTransform();
  Vector lo(MAXVALUE_FLOAT),hi(MINVALUE_FLOAT);
  for(Int corner=0;corner<8;++corner) {
   const Vector q=gridMatrix*Vector(corner&1?box.GetMax().x:box.GetMin().x,corner&2?box.GetMax().y:box.GetMin().y,corner&4?box.GetMax().z:box.GetMin().z);
   lo=Vector(Min(lo.x,q.x),Min(lo.y,q.y),Min(lo.z,q.z));hi=Vector(Max(hi.x,q.x),Max(hi.y,q.y),Max(hi.z,q.z));
  }
  PutVector(r+64,lo);PutVector(r+76,hi);
  CopyMem(label,r+88,f::kNameBytes);
  CopyMem(nano.GetFirst(),r+f::kRecord,Int(nanoBytes));
  ++count;
 }
 delta::W32(bytes.GetFirst(),f::kVersion);delta::W32(bytes.GetFirst()+4,count);
 if(found.IsEmpty())skipped=String("no VolumeObject in the evaluated cache (cache not built yet, or the object produces no grids)");
 VolumeDiagnostic(root,object,skipped.IsPopulated()?(found.IsEmpty()?String("Volume not rendered: ")+skipped:String("Volume grids not rendered: ")+skipped):String());
 if(!count) { // nothing renderable: retire the entity but keep the warning raised above
  if(root.volumeKnown){Word(delta::Volumes,root.id,0,0) iferr_return;}
  root.volumeOn=false;root.volumeBytes=0;root.volumeHash=0;root.volumeStamp=stamp;return maxon::OK;
 }
 const UInt32 size=UInt32(bytes.GetCount());
 if(!f::Valid(bytes.GetFirst(),size))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Volume: invalid grid descriptor (non-finite transform/bounds)."_s);
 const UInt64 hash=delta::Hash(bytes.GetFirst(),size);
 if(!root.volumeOn||hash!=root.volumeHash){Add({root.id,delta::Volumes,f::Geometry},bytes.GetFirst(),bytes.GetCount()) iferr_return;root.volumeHash=hash;}
 root.volumeBytes=size;root.volumeStamp=stamp;root.volumeOn=true;
 return maxon::OK;
}
maxon::Result<void> VolumeFields(Root& root,BaseObject* object,const Inherited& inheritance,Bool force)
{
 iferr_scope;
 namespace f=delta::volumes;
 if(!GeIsMainThreadAndNoDrawThread())return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Volume grid capture requires main/noDraw."_s);
 UChar matrix[48];PutMatrix(matrix,object->GetMg());
 if(!delta::ValidScalar({root.id,delta::Object,1},matrix,48))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Volume: invalid object transform."_s);
 const UInt64 material=MaterialId(inheritance.material) iferr_return;
 // Cyclex Object Tag Volume group (defaults when absent or disabled): Blender volume render settings.
 const BaseTag* tag=object->GetTag(kCinecyclesObjectTagId);
 const Bool useTag=tag&&tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED,true);
 const BaseContainer empty;const BaseContainer& settings=useTag?tag->GetDataInstanceRef():empty;
 const Bool objectSpace=settings.GetInt32(CC_OBJECT_VOLUME_SPACE,CC_OBJECT_VOLUME_SPACE_OBJECT)==CC_OBJECT_VOLUME_SPACE_OBJECT;
 // Object space: the worker keeps grids in Cinema units (cm) under a 0.01 object scale, so the step stays in cm;
 // world space steps are in metres.
 const Float step=settings.GetFloat(CC_OBJECT_VOLUME_STEP,0)*(objectSpace?1.0:kScale),clipping=settings.GetFloat(CC_OBJECT_VOLUME_CLIPPING,.001);
 const Bool fullPrecision=settings.GetInt32(CC_OBJECT_VOLUME_PRECISION,CC_OBJECT_VOLUME_PRECISION_HALF)==CC_OBJECT_VOLUME_PRECISION_FULL;
 UChar volumeSettings[16]{};PutFloat(volumeSettings,step);PutFloat(volumeSettings+4,clipping);delta::W32(volumeSettings+8,objectSpace?1:0);
 if(!f::ValidSettings(volumeSettings,16))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Volume: step size must be 0..1e6 m and clipping 0..1."_s);
 // Data/cache dirty covers edits; the frame covers Pyro and VDB sequences. Precision changes the payload.
 UInt64 stamp=UInt64(object->GetDirty(DIRTYFLAGS::DATA))|(UInt64(object->GetDirty(DIRTYFLAGS::CACHE))<<32);
 stamp=stamp*1099511628211ull^UInt64(document->GetTime().GetFrame(document->GetFps())+(1<<30));
 stamp=stamp*1099511628211ull^(fullPrecision?2u:1u);
 if(force||root.volumeStamp!=stamp||root.cacheDirty!=object->GetDirty(DIRTYFLAGS::CACHE))
  {VolumeGrids(root,object,stamp,fullPrecision) iferr_return;}
 if(!root.volumeOn)return maxon::OK; // no renderable grid (diagnosed) or cache not built yet
 UChar binding[8];delta::W64(binding,material);Add({root.id,delta::Volumes,f::Material},binding,8) iferr_return;
 Add({root.id,delta::Volumes,f::Transform},matrix,48) iferr_return;
 const auto state=ResolveObjectSettings(object,inheritance.objectProperties);
 UChar props[16];delta::W32(props,inheritance.visible&&!inheritance.layerExcluded&&!state.excluded?1:0);
 delta::W32(props+4,state.rays);delta::W32(props+8,state.holdout?1:0);delta::W32(props+12,state.passId);
 Add({root.id,delta::Volumes,f::Properties},props,16) iferr_return;
 Word(delta::Volumes,root.id,extra::kGeometryField,state.lightGroup) iferr_return;
 if(offline){motionFlags.Insert(root.id,state.motionTransform?1u:0u) iferr_return;}
 Add({root.id,delta::Volumes,f::Settings},volumeSettings,16) iferr_return;
 Word(delta::Volumes,root.id,0,1) iferr_return;root.volumeKnown=true;root.volumeMaterial=material;
 return maxon::OK;
}
