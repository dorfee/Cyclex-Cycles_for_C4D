// SPDX-License-Identifier: GPL-3.0-or-later
// Included by scene_export.cpp next to the incremental exporter. One-shot uses
// the same capture primitives, not its mailbox, observer or editor evaluation.
#include "final_motion.inc"
// Staged final scene: records [cursor,end) of s.finalOrder form one part of at most kFinalPartBytes
// (one oversized record gets a part of its own). Parts are merged by the worker before it validates/renders.
static constexpr Int kFinalPartBytes=256*1024*1024;
static Int FinalPartEnd(const IncrementalScene& s,Int cursor){
 Int bytes=delta::kHeader,end=cursor;
 while(end<s.finalOrder.GetCount()){
  const Int record=delta::kOperation+s.updates[s.finalOrder[end]].data.GetCount();
  if(end>cursor&&bytes+record>kFinalPartBytes)break;
  bytes+=record;++end;
 }
 return end;
}
static maxon::Result<void> BuildFinalPart(IncrementalScene& s,Int first,Int last,Bool partial,Bytes& out){
 iferr_scope;
 Int size=delta::kHeader;
 for(Int i=first;i<last;++i)size+=delta::kOperation+s.updates[s.finalOrder[i]].data.GetCount();
 out.Resize(size) iferr_return;auto* p=out.GetFirst();ClearMem(p,size);
 delta::W64(p,1);delta::W32(p+8,s.finalWidth);delta::W32(p+12,s.finalHeight);delta::W32(p+16,s.finalSamples);delta::W32(p+20,s.finalDevice);
 delta::W32(p+24,delta::kMagic);delta::W32(p+28,delta::kFull|(partial?delta::kPartial:0u));delta::W64(p+32,1);delta::W64(p+48,1);delta::W32(p+56,UInt32(last-first));
 Int cursor=delta::kHeader;
 for(Int i=first;i<last;++i){const auto& f=s.updates[s.finalOrder[i]];delta::W32(p+cursor,f.key.kind|(f.key.field<<16));delta::W32(p+cursor+4,unsigned(f.data.GetCount()));delta::W64(p+cursor+8,f.key.id);cursor+=delta::kOperation;CopyMem(f.data.GetFirst(),p+cursor,f.data.GetCount());cursor+=f.data.GetCount();}
 return maxon::OK;
}
// Next staged part after the one CaptureFinalScene returned. Valid until the next call.
Bool NextFinalSceneChunk(void* capture,const UChar** data,unsigned* size){
 auto* s=static_cast<IncrementalScene*>(capture);
 if(!s||!data||!size||s->finalCursor<=0||s->finalCursor>=s->finalOrder.GetCount())return false;
 const Int end=FinalPartEnd(*s,s->finalCursor);
 iferr(BuildFinalPart(*s,s->finalCursor,end,end<s->finalOrder.GetCount(),s->finalPart))return false;
 s->finalCursor=end;*data=s->finalPart.GetFirst();*size=unsigned(s->finalPart.GetCount());return true;
}
Bool CaptureFinalScene(BaseDocument* document,const render::Settings& settings,
 const render::Job& job,Bytes& bytes,String& error,OcioConverter* ocio,void*& capture,Bool& pending,const extra::Spec* extraSpec,Bool allowStaged){
 iferr_scope_handler {error=String(err.ToString());return false;};
 if(!document||!GeIsMainThreadAndNoDrawThread()||!render::Valid(settings)||!render::Valid(job)){
  error="Final capture requires the owned render document on the main/no-draw thread."_s;return false;}
 pending=false;
 Bool initial=capture==nullptr;
 if(initial)capture=NewObjClear(IncrementalScene);
 if(!capture)return false;
 auto& fresh=*static_cast<IncrementalScene*>(capture);
 if(initial){fresh.document=document;fresh.width=Int32(job.fullWidth);fresh.height=Int32(job.fullHeight);
 fresh.ocio=ocio;fresh.finalCamera=true;fresh.referenceOnly=false;fresh.offline=true;fresh.cycleStarted=GetTickCount64();
 if(extraSpec&&extra::Valid(*extraSpec))fresh.extraSpec=*extraSpec;
 fresh.MaterialFields(nullptr,1) iferr_return;
 fresh.Word(delta::Settings,1,0,1) iferr_return;fresh.Word(delta::Settings,1,1,0) iferr_return;
 if(!fresh.Poll(true)){error=fresh.error.IsPopulated()?fresh.error:"Final scene capture failed."_s;return false;}
 }
 // IO jobs own URLs/cache entries only. Main-thread slices retain the capture
 // and pin resolved assets until worker teardown, without blocking the UI on IO.
 if(!initial){
  fresh.ObserveMaterialImages();
  // Each main-thread slice takes its own public draw barrier. The previous
  // Poll already scheduled the matching redraw before returning to the UI.
  fresh.viewsStopped=false;
  finally {
   if(fresh.viewsStopped)EventAdd(EVENT::FORCEREDRAW|EVENT::NO_PREPARE_SCENE|EVENT::NO_MANAGER_UPDATES);
   fresh.viewsStopped=false;
  };
  // Retry only unresolved owned resources. Completed geometry is retained;
  // no evaluation of the editor document or repeated full scene capture.
  if(fresh.stats.pendingGeometry)
   for(auto& item:fresh.roots)if(item.active&&item.waitingCache){fresh.CheckRoot(item) iferr_return;}
  if(fresh.stats.pendingImages)
   for(auto& item:fresh.roots)if(item.active){
    Bool waiting=item.lightState.pending;for(const auto& light:item.generatedLights)waiting=waiting||light.lightState.pending;
    if(waiting)fresh.CheckRoot(item) iferr_return;
   }
  if(fresh.stats.pendingImages||fresh.stats.deferredMaterials)
   for(auto& item:fresh.materials)if(item.active&&(item.deferred ||
       (item.imagePending&&fresh.MaterialRetryDue(item,GetTickCount64())))){
    auto* source=static_cast<BaseMaterial*>(item.link->GetLink(document));
    if(source){fresh.MaterialFields(source,item.id,&item) iferr_return;}
   }
  fresh.CameraFields() iferr_return; // Disable automatic fill after an authored light finishes loading.
 }
 if(fresh.stats.pendingGeometry||fresh.stats.pendingImages||fresh.stats.deferredMaterials){
  pending=true;
  error=String("Waiting for final resources: geometry=")+String::IntToString(Int64(fresh.stats.pendingGeometry))+
   String(" images=")+String::IntToString(Int64(fresh.stats.pendingImages))+
   String(" deferred_materials=")+String::IntToString(Int64(fresh.stats.deferredMaterials));
  for(const auto& item:fresh.roots)if(item.active&&item.waitingCache&&error.GetLength()<8000){
   auto* source=static_cast<BaseObject*>(item.link->GetLink(document));
   String path=source?source->GetName():String("<expired>");
   for(auto* parent=source?source->GetUp():nullptr;parent&&path.GetLength()<4096;parent=parent->GetUp())path=parent->GetName()+String("/")+path;
   error+=String("\ngeometry entity=")+String::IntToString(Int64(item.id))+String(" path=")+path;
  }
  for(const auto& item:fresh.roots)if(item.active && item.lightState.pending && error.GetLength()<12000){
   auto *source=static_cast<BaseObject*>(item.link->GetLink(document));
   error+=String("\nlight resource entity=")+String::IntToString(Int64(item.id))+String(" name=")+(source?source->GetName():String("<expired>"));
  }
  for(const auto& item:fresh.materials)if(item.active&&(item.imagePending||item.deferred)&&error.GetLength()<12000){
   auto* source=static_cast<BaseMaterial*>(item.link->GetLink(document));
   error+=String("\nmaterial entity=")+String::IntToString(Int64(item.id))+String(" name=")+(source?source->GetName():String("<expired>"));
  }
  return true;
 }
 error=String();
 if(!fresh.motionCaptured){
  String motionWarning;CaptureMotion(fresh,document,settings,job,motionWarning) iferr_return;fresh.motionCaptured=true;
  if(motionWarning.IsPopulated())FeedbackDeferred(FeedbackLevel::Warning,"render.motion"_s,motionWarning);
 }
 UChar resolved[render::kBytes],window[render::kJobBytes];
 if(!render::Encode(settings,resolved,sizeof(resolved))||!render::Encode(job,window,sizeof(window)))return false;
 fresh.Add({1,delta::Settings,render::kSettingsField},resolved,sizeof(resolved)) iferr_return;
 fresh.Add({1,delta::Settings,render::kJobField},window,sizeof(window)) iferr_return;
 maxon::HashMap<UInt64,Int> latest;
 for(Int i=0;i<fresh.updates.GetCount();++i){const auto key=fresh.updates[i].key;const UInt64 packed=(key.id<<24)|(UInt64(key.kind)<<16)|key.field;latest.Insert(packed,i) iferr_return;}
 Int size=delta::kHeader;
 for(const auto& e:latest)size+=delta::kOperation+fresh.updates[e.GetValue()].data.GetCount();
 Int largest=0;for(const auto& e:latest)largest=Max(largest,fresh.updates[e.GetValue()].data.GetCount());
 // Whole scene may exceed one buffer only when the caller can stream staged parts; a single record never can.
 if(Int(delta::kHeader+delta::kOperation)+largest>Int(scene_limits::kMaxSnapshotBytes)||(size>Int(scene_limits::kMaxSnapshotBytes)&&!allowStaged)){
  // Diagnostic only: where the oversized packet comes from (kind ids = delta::Kind, 0 = other).
  static const Char* const kindName[10]={"other","Object","Camera","Material","Light","Mesh","Settings","Particle","Curves","Volumes"};
  Int kindBytes[10]={},kindCount[10]={},topBytes[3]={},topId[3]={},topKind[3]={};
  for(const auto& e:latest){
   const auto& f=fresh.updates[e.GetValue()];const Int n=f.data.GetCount();const Int k=f.key.kind<10?Int(f.key.kind):0;
   kindBytes[k]+=n;++kindCount[k];
   for(Int t=0;t<3;++t)if(n>topBytes[t]){
    for(Int u=2;u>t;--u){topBytes[u]=topBytes[u-1];topId[u]=topId[u-1];topKind[u]=topKind[u-1];}
    topBytes[t]=n;topId[t]=Int(f.key.id);topKind[t]=k;break;
   }
  }
  error=String("Final scene exceeds the negotiated scene transport limit: ")+String::IntToString(Int64(size/1048576))+
   String(" MiB of ")+String::IntToString(Int64(Int(scene_limits::kMaxSnapshotBytes)/1048576))+String(" MiB, ")+
   String::IntToString(Int64(latest.GetCount()))+String(" records. By kind:");
  for(Int k=0;k<10;++k)if(kindCount[k])error+=String(" ")+String(kindName[k])+String("=")+String::IntToString(Int64(kindBytes[k]/1048576))+
   String("MiB/")+String::IntToString(Int64(kindCount[k]));
  error+=String(". Largest:");
  for(Int t=0;t<3;++t)if(topBytes[t])error+=String(" ")+String(kindName[topKind[t]])+String("#")+String::IntToString(Int64(topId[t]))+
   String("=")+String::IntToString(Int64(topBytes[t]/1048576))+String("MiB");
  return false;
 }
 auto* node=FindRenderSettings(document);
 fresh.finalWidth=job.width;fresh.finalHeight=job.height;fresh.finalSamples=unsigned(settings.i(render::Samples));
 fresh.finalDevice=node?cinecycles::backend::Local(unsigned(node->GetDataInstanceRef().GetInt32(CC_DEVICE,cinema::Int32(cinecycles::backend::kDefault)))):cinecycles::backend::kDefault;
 if(fresh.stats.skippedHidden)GePrint(String("Cyclex Final: skipped ")+String::UIntToString(fresh.stats.skippedHidden)+String(" hidden mesh visits (~")+
  String::UIntToString(fresh.stats.skippedHiddenBytes/1048576)+String(" MiB of geometry); scene sent ")+String::IntToString(Int64(size/1048576))+String(" MiB"));
 fresh.finalOrder.Reset();fresh.finalCursor=0;
 for(const auto& e:latest){fresh.finalOrder.Append(e.GetValue()) iferr_return;}
 // Fits one buffer (or the caller cannot stage): exactly the previous single kFull message.
 // Otherwise the first part goes out here, the rest through NextFinalSceneChunk (worker merges, then renders).
 const Int end=(size<=Int(scene_limits::kMaxSnapshotBytes)||!allowStaged)?fresh.finalOrder.GetCount():FinalPartEnd(fresh,0);
 BuildFinalPart(fresh,0,end,end<fresh.finalOrder.GetCount(),bytes) iferr_return;
 fresh.finalCursor=end;
 return true;
}

void FreeFinalSceneCapture(void* capture){auto* state=static_cast<IncrementalScene*>(capture);DeleteObj(state);}
