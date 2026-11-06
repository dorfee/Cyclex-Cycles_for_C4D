// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside worker_bridge.cpp's anonymous namespace. No SDK pointers go
// to the worker. NET tasks reuse its existing persistent process/ACK barrier.
struct NetOutput {
 Output* output=nullptr;TeamFrame* server=nullptr;Bytes full,payload;
 render::Settings settings;render::Job region,tile;UInt64 hash=0;
 unsigned index=0,attempt=0,caps=0;UInt64 revision=1,scene=1;
 Bool done=false,failed=false,haveTask=false,havePixels=false,started=false;UInt64 previewGeneration=0,lastPreview=0;
 maxon::BaseArray<Float32> rgba,albedo,normal;
};
Bool NetExchange(NetOutput& context,unsigned operation,NetRenderBuffer& response,const UChar* extra=nullptr,unsigned extraBytes=0){
 iferr_scope_handler{context.failed=true;return false;};
 auto* vps=context.output->vps;if(!vps->net||!vps->net->_renderJob||!vps->net->_service)return false;
 NetRenderBuffer request;request.id=kNetMessage;request.job=vps->net->_renderJob->GetUuid();request.size=Int32(kNetHeader+extraBytes);request.data=NewMemClear(UChar,request.size) iferr_return;
 auto* p=static_cast<UChar*>(request.data);delta::W32(p,kNetMagic);delta::W32(p+4,1);delta::W32(p+8,operation);delta::W32(p+12,context.region.frame);
 delta::W32(p+16,context.index);delta::W32(p+20,context.attempt);delta::W32(p+24,context.region.fullWidth);delta::W32(p+28,context.region.fullHeight);
 delta::W32(p+32,context.tile.x);delta::W32(p+36,context.tile.y);delta::W32(p+40,context.tile.width);delta::W32(p+44,context.tile.height);delta::W64(p+48,context.hash);delta::W32(p+56,context.caps);
 if(extraBytes)CopyMem(extra,p+kNetHeader,extraBytes);
 Bool ok=false;
 if(context.server)ok=TeamFrameMessage(context.server,vps->net->_service->GetUuid(),request,&response);
 else ok=NetSendData(vps->net->_service,vps->net->_renderJob->GetServerUuid(),&request,&response,vps->thread)==MESSAGERESULT::OK;
 if(!ok||!response.data||response.size<Int32(kNetHeader)||response.job!=request.job||response.id!=Int32(kNetMessage))return false;
 const auto* r=static_cast<const UChar*>(response.data);
 if(delta::R32(r)!=kNetMagic||delta::R32(r+4)!=1||delta::R32(r+12)!=context.region.frame||delta::R64(r+48)!=context.hash)return false;
 return true;
}
bool NetCancelled(void* p){auto& c=*static_cast<NetOutput*>(p);return c.failed||Cancelled(c.output);}
bool NetFinished(void* p){return static_cast<NetOutput*>(p)->done;}
bool NetChanged(void*){return false;}
void NetIdentity(void* p,const client::PathChar* executable,const char* text,unsigned size,unsigned caps){auto& c=*static_cast<NetOutput*>(p);c.caps=caps;Identity(c.output,executable,text,size,caps);
 NetRenderBuffer response;const char sha[]=CINECYCLES_CYCLES_SHA;
 // Require the worker's actual pinned core, not just the package/plugin label.
 Bool pinned=false;for(unsigned i=0;i+40<=size;++i)if(!memcmp(text+i,sha,40)){pinned=true;break;}
 if(!pinned||!NetExchange(c,NetHello,response,reinterpret_cast<const UChar*>(sha),sizeof(sha))||delta::R32(static_cast<const UChar*>(response.data)+8)!=NetAccepted){c.failed=true;Fail(*c.output,"net.capabilities"_s,"A Team Render worker has incompatible core/capabilities. No scene was sent to it."_s);}
}
void NetError(void* p,unsigned code,const char* text,unsigned size){auto& c=*static_cast<NetOutput*>(p);WorkerError(c.output,code,text,size);if(code!=9){c.failed=true;NetRenderBuffer response;NetExchange(c,NetAbort,response);}}
void NetDiagnostic(void* p,const UChar* bytes,unsigned size){Diagnostic(static_cast<NetOutput*>(p)->output,bytes,size);}
void NetPreview(NetOutput& c){if(!c.server||GetTickCount64()-c.lastPreview<200)return;Bytes pixels;render::Job region;if(TeamFramePreview(c.server,pixels,region,c.previewGeneration)){const auto saved=c.output->request;c.output->request=region;WriteFrame(c.output,reinterpret_cast<const float*>(pixels.GetFirst()),region.width,region.height);c.output->request=saved;c.lastPreview=GetTickCount64();}}
void NetProgress(void* p,unsigned samples,unsigned total){auto& c=*static_cast<NetOutput*>(p);if(c.server){Progress(c.output,samples,total);NetPreview(c);}NetRenderBuffer response;if(c.haveTask&&!NetExchange(c,NetPulse,response))c.failed=true;}
bool NetPixels(void* p,const float* values,unsigned w,unsigned h){iferr_scope_handler{return false;};auto& c=*static_cast<NetOutput*>(p);if(w!=c.tile.width||h!=c.tile.height)return false;c.rgba.Resize(Int(w)*h*4) iferr_return;CopyMem(values,c.rgba.GetFirst(),Int(w)*h*4*sizeof(float));c.havePixels=true;if(c.server){const auto saved=c.output->request;c.output->request=c.tile;const bool ok=WriteFrame(c.output,values,w,h);c.output->request=saved;if(!ok)return false;}return true;}
bool NetAux(void* p,const float* a,const float* n,unsigned w,unsigned h){iferr_scope_handler{return false;};auto& c=*static_cast<NetOutput*>(p);if(w!=c.tile.width||h!=c.tile.height)return false;const Int count=Int(w)*h*3;c.albedo.Resize(count) iferr_return;c.normal.Resize(count) iferr_return;CopyMem(a,c.albedo.GetFirst(),count*sizeof(float));CopyMem(n,c.normal.GetFirst(),count*sizeof(float));return true;}
bool NetEndRevision(void* p){
 iferr_scope_handler{return false;};auto& c=*static_cast<NetOutput*>(p);const UInt64 pixels=UInt64(c.tile.width)*c.tile.height;const Bool aux=c.settings.b(render::Denoise);
 if(!c.havePixels||c.rgba.GetCount()!=Int(pixels*4)||(aux&&(c.albedo.GetCount()!=Int(pixels*3)||c.normal.GetCount()!=Int(pixels*3))))return false;
 Bytes data;data.Resize(Int(pixels*(aux?40:16))) iferr_return;auto* out=data.GetFirst();
 for(Int i=0;i<c.rgba.GetCount();++i)delta::WF(out+i*4,c.rgba[i]);
 if(aux)for(Int i=0;i<c.albedo.GetCount();++i){delta::WF(out+(pixels*4+i)*4,c.albedo[i]);delta::WF(out+(pixels*7+i)*4,c.normal[i]);}
 NetRenderBuffer response;if(!NetExchange(c,NetSubmit,response,out,unsigned(data.GetCount())))return false;const auto state=delta::R32(static_cast<const UChar*>(response.data)+8);
 if(state!=NetAccepted&&state!=NetStale)return false;
 c.haveTask=false;c.havePixels=false;return true;
}
Bool ReplaceNetJob(Bytes& bytes,const render::Job& request){
 if(bytes.GetCount()<delta::kHeader)return false;UChar window[render::kJobBytes];if(!render::Encode(request,window,sizeof(window)))return false;
 auto* p=bytes.GetFirst();delta::W32(p+8,request.width);delta::W32(p+12,request.height);unsigned cursor=delta::kHeader;
 for(unsigned i=0;i<delta::R32(p+56);++i){if(cursor+delta::kOperation>unsigned(bytes.GetCount()))return false;const unsigned key=delta::R32(p+cursor),size=delta::R32(p+cursor+4);cursor+=delta::kOperation;if(size>unsigned(bytes.GetCount())-cursor)return false;if((key&65535)==delta::Settings&&(key>>16)==render::kJobField){if(size!=sizeof(window))return false;CopyMem(window,p+cursor,size);return true;}cursor+=size;}
 return false;
}
bool NetNext(void* p,client::Options& options){
 iferr_scope_handler{static_cast<NetOutput*>(p)->failed=true;return false;};auto& c=*static_cast<NetOutput*>(p);if(c.failed||c.done)return false;
 NetRenderBuffer response;if(!NetExchange(c,NetAcquire,response)){c.failed=true;return false;}
 const auto* r=static_cast<const UChar*>(response.data);const unsigned state=delta::R32(r+8);
 if(state==NetDone){c.done=true;return false;}if(state==NetWait){NetPreview(c);return false;}if(state!=NetTask){c.failed=true;return false;}
 c.index=delta::R32(r+16);c.attempt=delta::R32(r+20);c.tile=c.region;c.tile.x=delta::R32(r+32);c.tile.y=delta::R32(r+36);c.tile.width=delta::R32(r+40);c.tile.height=delta::R32(r+44);c.tile.route=render::TeamSingleFrame;
 if(!render::Valid(c.tile)){c.failed=true;return false;}
 if(!c.started){c.payload.CopyFrom(c.full) iferr_return;if(!ReplaceNetJob(c.payload,c.tile))return false;}
 else {
  ++c.revision;++c.scene;c.payload.Resize(delta::kHeader+delta::kOperation+render::kJobBytes) iferr_return;auto* b=c.payload.GetFirst();ClearMem(b,c.payload.GetCount());
  delta::W64(b,c.revision);delta::W32(b+8,c.tile.width);delta::W32(b+12,c.tile.height);delta::W32(b+16,unsigned(c.settings.i(render::Samples)));delta::W32(b+20,delta::R32(c.full.GetFirst()+20));delta::W32(b+24,delta::kMagic);delta::W64(b+32,1);delta::W64(b+40,c.scene-1);delta::W64(b+48,c.scene);delta::W32(b+56,1);delta::W32(b+64,delta::Settings|(render::kJobField<<16));delta::W32(b+68,render::kJobBytes);delta::W64(b+72,1);if(!render::Encode(c.tile,b+80,render::kJobBytes))return false;
 }
 c.started=true;c.haveTask=true;c.havePixels=false;options.payload=c.payload.GetFirst();options.payload_size=unsigned(c.payload.GetCount());options.width=c.tile.width;options.height=c.tile.height;options.revision=c.revision;options.message_type=c.revision==1?delta::kLoad:delta::kUpdate;return true;
}
bool NetApplied(void* p,unsigned long long epoch,unsigned long long scene,unsigned long long revision){auto& c=*static_cast<NetOutput*>(p);return epoch==1&&scene==c.scene&&revision==c.revision;}
RENDERRESULT RunDistributed(Output& output,Bytes& full,const client::PathChar* executable,const client::PathChar* directory,TeamFrame* server){
 iferr_scope_handler{return RENDERRESULT::OUTOFMEMORY;};
 NetOutput context;context.output=&output;context.server=server;context.region=output.request;context.region.route=render::TeamSingleFrame;
 if(!ReadDocumentRenderSettings(output.vps->doc,false,context.settings))return RENDERRESULT::FAILED;
 UChar encoded[render::kBytes];if(!render::Encode(context.settings,encoded,sizeof(encoded)))return RENDERRESULT::FAILED;UChar deviceBytes[4];delta::W32(deviceBytes,delta::R32(full.GetFirst()+20));context.hash=delta::Hash(deviceBytes,sizeof(deviceBytes),delta::Hash(encoded,sizeof(encoded)));context.full.CopyFrom(full) iferr_return;
 client::Options options{};options.executable=executable;options.resources=directory;options.progressive=true;options.incremental=true;options.final_scene=true;options.required_features=render::kSettingsFeature|render::kFinalFeature|render::kWindowFeature|(context.settings.b(render::Denoise)?render::kAuxFeature:0);
 options.context=&context;options.cancelled=NetCancelled;options.frame=NetPixels;options.auxiliary=context.settings.b(render::Denoise)?NetAux:nullptr;options.end_revision=NetEndRevision;options.finished=NetFinished;options.next=NetNext;options.changed=NetChanged;options.identity=NetIdentity;options.error=NetError;options.diagnostic=NetDiagnostic;options.progress=NetProgress;options.applied=NetApplied;
 client::Handle pause;pause.h=CreateEventW(nullptr,FALSE,FALSE,nullptr);if(!pause.h)return RENDERRESULT::OUTOFMEMORY;
 const ULONGLONG initialDeadline=GetTickCount64()+120000;
 while(!NetNext(&context,options)&&!context.done&&!NetCancelled(&context)&&GetTickCount64()<initialDeadline)WaitForSingleObject(pause.h,20);
 client::Result result=client::Result::Ok;
 if(context.haveTask)result=client::Run(options);
 if(context.failed||(!context.done&&result!=client::Result::Ok)){if(context.haveTask){NetRenderBuffer response;NetExchange(context,NetAbort,response);}return Cancelled(&output)?RENDERRESULT::USERBREAK:RENDERRESULT::FAILED;}
 if(!context.done){Fail(output,"net.timeout"_s,"Team frame did not complete within the preparation timeout."_s);return RENDERRESULT::FAILED;}
 NetRenderBuffer leave;
 if(!NetExchange(context,NetLeave,leave)){Fail(output,"net.cleanup"_s,"Could not confirm client worker teardown to the server."_s);return RENDERRESULT::FAILED;}
 if(!server)return RENDERRESULT::OK;
 const ULONGLONG closeDeadline=GetTickCount64()+120000;
 while(!TeamFrameClientsClosed(server)&&!Cancelled(&output)&&GetTickCount64()<closeDeadline)WaitForSingleObject(pause.h,20);
 if(!TeamFrameClientsClosed(server)||Cancelled(&output)){TeamFrameCompleted(server,false);return Cancelled(&output)?RENDERRESULT::USERBREAK:RENDERRESULT::FAILED;}
 Bytes merged;String error;render::Job region;
 if(!TeamFrameResult(server,merged,region,error)){Fail(output,"net.assembly"_s,error);return RENDERRESULT::FAILED;}
 output.request=region;
 if(context.settings.b(render::Denoise)){
  Bytes payload;payload.Resize(24+merged.GetCount()) iferr_return;auto* b=payload.GetFirst();ClearMem(b,24);delta::W64(b,1);delta::W32(b+8,region.width);delta::W32(b+12,region.height);delta::W32(b+16,1);delta::W32(b+20,1);CopyMem(merged.GetFirst(),b+24,merged.GetCount());
  client::Options denoise{};denoise.executable=executable;denoise.resources=directory;denoise.payload=b;denoise.payload_size=unsigned(payload.GetCount());denoise.width=region.width;denoise.height=region.height;denoise.revision=1;denoise.progressive=true;denoise.message_type=render::kDenoiseMessage;denoise.required_features=render::kAuxFeature;denoise.context=&output;denoise.cancelled=Cancelled;denoise.frame=WriteFrame;denoise.progress=Progress;denoise.error=WorkerError;denoise.identity=Identity;
  result=client::Run(denoise);
 }else if(!WriteFrame(&output,reinterpret_cast<const float*>(merged.GetFirst()),region.width,region.height))result=client::Result::FrameFailed;
 const Bool ok=result==client::Result::Ok&&!output.failed;TeamFrameCompleted(server,ok);return ok?RENDERRESULT::OK:Cancelled(&output)?RENDERRESULT::USERBREAK:RENDERRESULT::FAILED;
}
