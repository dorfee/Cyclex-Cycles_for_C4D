// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Light Group / Puzzle Matte pass layout of a document (main thread only): the wire Spec
// plus host-side labels and native Cinema AOV layers, one entry per extra plane.
#include "save_here.h"
#include "object_settings.h"
#include "../res/description/tcclight.h"
namespace cinecycles::save_here {
struct ExtraLayout {
 extra::Spec spec;
 maxon::BaseArray<String> labels; // IPR menu text, per plane: light groups (hash order), then mattes
 maxon::BaseArray<String> layers; // Cinema Multi-Pass layer names, per plane
 maxon::BaseArray<Int32> buffers; // native VPBUFFER_AOV sub-IDs, per plane
 Bool groupsTruncated=false;
};
namespace detail {
inline maxon::Result<void> AddGroup(const String& name,maxon::BaseArray<UInt32>& hashes,maxon::BaseArray<String>& names){
 iferr_scope;
 if(!name.IsPopulated())return maxon::OK;
 const UInt32 hash=LightGroupHash(name);
 Int at=0;
 while(at<hashes.GetCount()&&hashes[at]<hash)++at;
 if(at<hashes.GetCount()&&hashes[at]==hash)return maxon::OK;
 hashes.Insert(at,hash) iferr_return;names.Insert(at,name) iferr_return;
 return maxon::OK;
}
inline maxon::Result<void> CollectGroups(BaseObject* object,maxon::BaseArray<UInt32>& hashes,maxon::BaseArray<String>& names){
 iferr_scope;
 for(;object;object=object->GetNext()){
  for(BaseTag* tag=object->GetFirstTag();tag;tag=tag->GetNext()){
   const auto& d=tag->GetDataInstanceRef();
   if(!d.GetBool(CC_TAG_ENABLED,true))continue;
   if(tag->GetType()==kCinecyclesLightTagId){AddGroup(d.GetString(CC_LIGHT_LIGHT_GROUP),hashes,names) iferr_return;}
   else if(tag->GetType()==kCinecyclesObjectTagId&&d.GetInt32(CC_OBJECT_TAG_VERSION)>=Int32(object_settings::kVersion)&&d.GetBool(CC_OBJECT_OVERRIDE_LIGHTGROUP))
    {AddGroup(d.GetString(CC_OBJECT_LIGHT_GROUP),hashes,names) iferr_return;}
  }
  CollectGroups(object->GetDown(),hashes,names) iferr_return;
 }
 return maxon::OK;
}
}
// Extra planes requested by the Render Settings AOV tab for this document.
inline maxon::Result<void> BuildExtra(const BaseContainer& b,BaseDocument* doc,ExtraLayout& out){
 iferr_scope;
 out.spec={};out.labels.Reset();out.layers.Reset();out.buffers.Reset();out.groupsTruncated=false;
 if(LightGroupsOn(b)&&doc){
  maxon::BaseArray<UInt32> hashes;maxon::BaseArray<String> names;
  detail::CollectGroups(doc->GetFirstObject(),hashes,names) iferr_return;
  out.groupsTruncated=hashes.GetCount()>Int(extra::kMaxLightGroups);
  for(Int i=0;i<hashes.GetCount()&&i<Int(extra::kMaxLightGroups);++i){
   out.spec.group[out.spec.groups++]=hashes[i];
   out.labels.Append(String("Light Group: ")+names[i]) iferr_return;
   out.layers.Append(LightGroupLayerName(names[i])) iferr_return;
   out.buffers.Append(LightGroupBufferId(hashes[i])) iferr_return;
  }
  if(b.GetBool(AovLightRemainder,false)){
   out.spec.remainder=1;
   out.labels.Append(String("Light Group: (Remainder)")) iferr_return;
   out.layers.Append(LightGroupLayerName(String("Remainder"))) iferr_return;
   out.buffers.Append(LightGroupBufferId(kRemainderHash)) iferr_return;
  }
 }
 for(UInt k=0;k<kMatteSlots;++k){
  if(!MatteOn(b,k))continue;
  String ids;
  for(UInt c=0;c<3;++c){
   const UInt v=MatteIndex(b,k,c);out.spec.ids[out.spec.mattes][c]=UInt32(v);
   ids+=String(c==0?" R ":(c==1?" G ":" B "))+(v?String::UIntToString(v):String("-"));
  }
  ++out.spec.mattes;
  out.labels.Append(String("Puzzle Matte ")+String::UIntToString(k+1)+String(":")+ids) iferr_return;
  out.layers.Append(MatteName(k)) iferr_return;
  out.buffers.Append(MatteBufferId(k)) iferr_return;
 }
 return maxon::OK;
}
}
