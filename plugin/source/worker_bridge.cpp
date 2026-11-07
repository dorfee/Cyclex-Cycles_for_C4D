// SPDX-License-Identifier: GPL-3.0-or-later
// Native PV output adapted from SDK examples_ocio.cpp and Maxon's VideoPost
// renderer contract. Scene translation is shared with IPR. Cinema owns files.
#include "../../core/worker_client.h"
#include "../../core/worker_location.h"
#include "maxon/utilities/undef_win_macros.h"
#include "scene_bridge.h"
#include "render_settings.h"
#include "feedback.h"
#include "build_version.h"
#include "save_here.h"
#include "lux_parameter_access.h"
#include "ddoc.h"
#include "lib_net.h"
#include "team_render.h"
#include "maxon/thread.h"
#include "maxon/job.h"
#include "../../core/platform/win32_compat.h" // POSIX only; empty on Windows.
namespace cinecycles {
using namespace cinema;
namespace {
volatile LONG g_finalRenderActive=0;
struct Output {
 VideoPostStruct* vps=nullptr;VPBuffer* buffer=nullptr;VPBuffer* alpha=nullptr;
 const OcioConverter* ocio=nullptr;Bool basicNonlinear=false;maxon::StrongRef<presentation::Snapshot> viewSnapshot;client::Handle preparationWait;
 save_here::Job saver;
 render::Job request;maxon::BaseArray<Float32> line,alphaLine;
 ULONGLONG started=GetTickCount64(),firstFrame=0;unsigned samples=0,total=0;
 FeedbackContext context;Bool failed=false;String error;void* capture=nullptr;
};
String Utf8Text(const char* text,unsigned size){char buffer[4096]{};const unsigned count=size<sizeof(buffer)-1?size:sizeof(buffer)-1;if(text&&count)memcpy(buffer,text,count);return String(buffer,STRINGENCODING::UTF8);}
bool Cancelled(void* p){const auto& o=*static_cast<Output*>(p);return o.vps->thread&&o.vps->thread->TestBreak();}
void Progress(void* p,unsigned samples,unsigned total){auto& o=*static_cast<Output*>(p);o.samples=samples;o.total=total;
 auto* bitmap=reinterpret_cast<MultipassBitmap*>(o.buffer);
 bitmap->SetData(BASEBITMAP_DATA_PROGRESS_ACTION,GeData(String("Cycles ")+String::IntToString(Int32(samples))+String(" / ")+String::IntToString(Int32(total))+String(" samples")));
 bitmap->SetData(BASEBITMAP_DATA_PROGRESS_FRAME,GeData(total?Float(samples)/Float(total):Float(0)));
 bitmap->SetData(BASEBITMAP_DATA_PROGRESS_TIME,GeData(String::FloatToString(Float(GetTickCount64()-o.started)/1000.0)+String(" s")));
}
void WorkerError(void* p,unsigned code,const char* text,unsigned size){auto& o=*static_cast<Output*>(p);if(code==9||o.failed)return;o.failed=true;
 o.error=Utf8Text(text,size);FeedbackDeferred(FeedbackLevel::Error,"worker.error"_s,o.error,o.context);}
String PathText(const client::PathChar* path){
#if defined(_WIN32)
 return String(reinterpret_cast<const maxon::Utf16Char*>(path));
#else
 String text;text.SetCString(path?path:"",-1,STRINGENCODING::UTF8);return text;
#endif
}
void Identity(void* p,const client::PathChar* executable,const char* text,unsigned size,unsigned caps){auto& o=*static_cast<Output*>(p);
 FeedbackDeferred(FeedbackLevel::Info,"worker.identity"_s,Utf8Text(text,size)+String(" executable=")+PathText(executable)+String(" capabilities=")+String::UIntToString(caps),o.context);}
void Diagnostic(void* p,const unsigned char* bytes,unsigned size){auto& o=*static_cast<Output*>(p);char name[1024]{};o.context.document.GetCString(name,sizeof(name),STRINGENCODING::UTF8);FeedbackWorkerDiagnostic(bytes,size,name);}
bool Applied(void*,unsigned long long epoch,unsigned long long scene,unsigned long long revision){return epoch==1&&scene==1&&revision==1;}
Bool Fail(Output& output,const String& code,const String& text){output.failed=true;output.error=text;FeedbackDeferred(FeedbackLevel::Error,code,text,output.context);return false;}
Bool ValidateAlphaBuffers(Output& o) {
 if(!o.buffer || (o.buffer->GetCpp()!=3 && o.buffer->GetCpp()!=4))
  return Fail(o,"render.alpha_buffer"_s,"Combined requires an RGB/RGBA Picture Viewer buffer; no image was rendered."_s);
 if(!o.alpha || o.alpha->GetCpp()!=1 || o.alpha->GetBt()!=32 ||
    o.alpha->GetBw()!=o.buffer->GetBw() || o.alpha->GetBh()!=o.buffer->GetBh())
  return Fail(o,"render.alpha_buffer"_s,"Missing or incompatible Float32 alpha buffer for Combined. Alpha was not silently discarded."_s);
 return true;
}
bool WriteFrame(void* p,const float* pixels,unsigned width,unsigned height){
 iferr_scope_handler{return false;};auto& o=*static_cast<Output*>(p);
 if(!pixels||width!=o.request.width||height!=o.request.height)return false;
 if(o.saver.enabled){o.saver.raw.Resize(Int(width)*height*4) iferr_return;CopyMem(pixels,o.saver.raw.GetFirst(),Int(width)*height*4*sizeof(Float32));}
 const Int32 channels=o.buffer->GetCpp();
 o.line.Resize(Int(width)*channels) iferr_return;o.alphaLine.Resize(width) iferr_return;
 if(!o.firstFrame)o.firstFrame=GetTickCount64()-o.started;
 for(unsigned y=0;y<height;++y){if(Cancelled(p))return false;
  for(unsigned x=0;x<width;++x){const float* px=pixels+(UInt64(y)*width+x)*4;const Float a=px[3];Vector color(px[0],px[1],px[2]);
   // Convert associated RGB via straight RGB, then restore association. Save's
   // Straight Alpha remains Cinema's responsibility, not a second conversion.
   if(o.viewSnapshot){
    color=Vector(presentation::PrepareAssociated(*o.viewSnapshot,px));
   } else if(o.ocio||o.basicNonlinear){if(a>0)color/=a;else color=Vector(0);
    if(o.ocio)color=o.ocio->TransformColor(color,COLORSPACETRANSFORMATION::OCIO_LINEAR_TO_RENDERING);
    else color=Vector(BasicTransformColor(color,COLORSPACETRANSFORMATION::LINEAR_TO_SRGB));color*=a;}
   const Int offset=Int(x)*channels;o.line[offset]=Float32(color.x);o.line[offset+1]=Float32(color.y);o.line[offset+2]=Float32(color.z);
   if(channels==4)o.line[offset+3]=Float32(a);o.alphaLine[x]=Float32(a);
  }
  if(!o.buffer->SetLine(Int32(o.request.x),Int32(o.request.y+y),Int32(width),o.line.GetFirst(),32,false))
   return Fail(o,"render.rgba_write"_s,"Cannot write Combined RGB/RGBA to Picture Viewer."_s);
  if(Cancelled(p))return false;
  if(!o.alpha->SetLine(Int32(o.request.x),Int32(o.request.y+y),Int32(width),o.alphaLine.GetFirst(),32,false))
   return Fail(o,"render.alpha_write"_s,"Cannot write Combined alpha to Picture Viewer; the render is incomplete."_s);
 }
 return true;
}
Bool Prepare(Output& output,BaseVideoPost* node,Bytes& payload){
 iferr_scope_handler{return Fail(output,"render.capture"_s,String(err.ToString()));};
 auto* vps=output.vps;const BaseContainer effective=vps->render->GetRenderData();
 if(vps->net&&(!vps->net->_renderJob||!vps->net->_service||!vps->net->_renderJob->GetRenderData()))return Fail(output,"net.context"_s,"Invalid Team Render context; no local render was substituted."_s);
 capability::Request requirements;requirements.route=IsTeamSingleFrame(vps)?render::TeamSingleFrame:vps->net?render::TeamAnimation:render::PictureViewer;
 requirements.stereo=effective.GetBool(RDATA_STEREO);requirements.multipass=effective.GetBool(RDATA_MULTIPASS_ENABLE);requirements.subframes=vps->subframe_cnt>1||vps->field_cnt>1;requirements.synchronous=GeIsMainThread();
 const auto issue=capability::Validate(requirements);if(issue!=capability::Issue::None)return Fail(output,"render.unsupported"_s,String(capability::Explain(issue)));
 output.request.fullWidth=unsigned(output.buffer->GetBw());output.request.fullHeight=unsigned(output.buffer->GetBh());
 output.request.width=output.request.fullWidth;output.request.height=output.request.fullHeight;
 output.request.frame=unsigned(vps->time.GetFrame(vps->fps));output.request.route=vps->net?render::TeamAnimation:render::PictureViewer;
 if(effective.GetBool(RDATA_RENDERREGION)){
  const Int32 left=effective.GetInt32(RDATA_RENDERREGION_LEFT),top=effective.GetInt32(RDATA_RENDERREGION_TOP);
  const Int32 right=effective.GetInt32(RDATA_RENDERREGION_RIGHT),bottom=effective.GetInt32(RDATA_RENDERREGION_BOTTOM);
  if(left<0||top<0||right<left||bottom<top||right>=Int32(output.request.fullWidth)||bottom>=Int32(output.request.fullHeight))return Fail(output,"render.region"_s,"Invalid Render Region bounds; no full-frame substitution was made."_s);
  output.request.x=unsigned(left);output.request.y=unsigned(top);output.request.width=unsigned(right-left+1);output.request.height=unsigned(bottom-top+1);
 }
 if(!render::Valid(output.request))return Fail(output,"render.dimensions"_s,"Render extent exceeds the supported transport limit."_s);
 render::Settings settings;
 if(!ReadRenderSettings(node->GetDataInstanceRef(),false,Int32(output.request.frame),settings))return Fail(output,"render.settings"_s,"Invalid Final Render settings."_s);
 {
  // Same rule as the captured payload (ReadDocumentRenderSettings): the effective
  // Save > Alpha Channel of this render requests a transparent camera background.
  RenderData* rd=vps->doc->GetActiveRenderData();
  const HostAlpha source=ApplyHostAlpha(&effective,rd?rd->GetFirstVideoPost():nullptr,settings);
  String files;
  if(effective.GetBool(RDATA_ALPHACHANNEL))
   files=effective.GetBool(RDATA_STRAIGHTALPHA)?String(". Cinema Save writes straight alpha."):String(". Cinema Save writes premultiplied alpha.");
  else if(source==HostAlpha::SaveHere)
   files=String(". Cinema Save > Alpha Channel is off (its file has no alpha); Cyclex Save Here writes its own RGBA.");
  else files=String(". Save > Alpha Channel is off: Cinema Save files get no alpha.");
  FeedbackDeferred(FeedbackLevel::Info,"render.alpha_source"_s,String("Transparent background: ")+String(HostAlphaName(source))+files,output.context);
 }
 requirements.denoise=settings.b(render::Denoise);requirements.timeLimit=settings.f(render::TimeLimit);requirements.pixels=UInt64(output.request.width)*output.request.height;
 const auto configuredIssue=capability::Validate(requirements);if(configuredIssue!=capability::Issue::None)return Fail(output,"render.unsupported"_s,String(capability::Explain(configuredIssue)));
 output.preparationWait.h=CreateEventW(nullptr,FALSE,FALSE,nullptr);if(!output.preparationWait.h)return false;
 const ULONGLONG captureStart=GetTickCount64(),deadline=captureStart+120000;
 // Small main-thread requests leave it free to process Preview cleanup. No UI
 // pump, StopAllThreads, GeSleep, or worker started before IPR teardown.
 Bool stopped=false;
 while(!stopped&&!Cancelled(&output)&&GetTickCount64()<deadline){
  const auto result=maxon::ExecuteOnMainThread([]()->maxon::Result<Bool>{return StopPreviewForFinal();},maxon::WAITMODE::RETURN_ON_CANCEL,maxon::Seconds(1));
  iferr(stopped=result){return Fail(output,"render.main_thread"_s,"Main-thread render preparation could not be serviced; the requested entry point is not supported in this context."_s);}
  if(!stopped)WaitForSingleObject(output.preparationWait.h,20);
 }
 if(!stopped||Cancelled(&output))return Fail(output,"render.cancelled"_s,"Render preparation was cancelled or timed out while stopping IPR."_s);
 Bool captured=false,pending=true,colorLogged=false;String lastPending;
 while(pending&&!Cancelled(&output)&&GetTickCount64()<deadline){
 const auto result=maxon::ExecuteOnMainThread([&]()->maxon::Result<Bool>{
  iferr_scope;
  if(Cancelled(&output))return false;
  if(!output.saver.enabled) { save_here::Prepare(output.saver,node,vps,effective.GetBool(RDATA_RENDERREGION)) iferr_return; }
  if(!output.viewSnapshot && presentation::HasSettings(node->GetDataInstanceRef())) {
   output.viewSnapshot=presentation::Make(vps->doc,presentation::Read(node->GetDataInstance())) iferr_return;
  }
  if(!output.ocio&&lux::Integer(*vps->doc,DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO){output.ocio=OcioConverter::Init(vps->doc) iferr_return;}
  else {const InitRenderStruct init(vps->doc);output.basicNonlinear=!init.linear_workflow;}
  if(!colorLogged){colorLogged=true; // which colour path writes the Picture Viewer buffer (see WriteFrame)
   const Bool ocioDoc=lux::Integer(*vps->doc,DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO;
   FeedbackDeferred(FeedbackLevel::Info,"render.color_path"_s,String("document=")+String(ocioDoc?"OCIO":"Basic")+String(" path=")+
    String(output.viewSnapshot?"Cyclex Look/view transform baked into PV buffer":output.ocio?"OCIO linear -> rendering space":output.basicNonlinear?"Basic linear -> sRGB (linear workflow off)":"scene linear, no transform")+
    String(" | PV profiles: rendering=linear default, view/display=Cyclex Look"),output.context);}
  return CaptureFinalScene(vps->doc,settings,output.request,payload,output.error,const_cast<OcioConverter*>(output.ocio),output.capture,pending);
 },maxon::WAITMODE::RETURN_ON_CANCEL,maxon::Seconds(120));
 iferr(captured=result){return Fail(output,"render.capture_context"_s,"Final capture timed out/cancelled or could not run on the main thread. No worker was started."_s);}
 if(!captured)return Fail(output,"render.capture"_s,output.error.IsPopulated()?output.error:"Final capture cancelled."_s);
 if(pending){
  if(output.error!=lastPending){FeedbackDeferred(FeedbackLevel::Info,"render.capture_wait"_s,output.error,output.context);lastPending=output.error;}
  WaitForSingleObject(output.preparationWait.h,20);
 }
 }
 if(pending)return Fail(output,"render.capture_timeout"_s,String("Resource preparation timed out or was cancelled; no incomplete final render was started.\n")+output.error);
 FeedbackDeferred(FeedbackLevel::Info,"render.capture"_s,String("frame=")+String::UIntToString(output.request.frame)+String(" capture_ms=")+String::UIntToString(GetTickCount64()-captureStart)+String(" bytes=")+String::IntToString(payload.GetCount()),output.context);
 return true;
}
#include "team_render_client.inc"
}
static RENDERRESULT RenderFinalInternal(BaseVideoPost* node,VideoPostStruct* vps,TeamFrame* team){
 iferr_scope_handler{return RENDERRESULT::OUTOFMEMORY;};
 if(!node||!vps||!vps->doc||!vps->render)return RENDERRESULT::FAILED;
 if(InterlockedCompareExchange(&g_finalRenderActive,1,0)){FeedbackDeferred(FeedbackLevel::Error,"render.busy"_s,"Another final render is active in this Cinema process. No second worker was launched."_s);return RENDERRESULT::FAILED;}
 finally {InterlockedExchange(&g_finalRenderActive,0);};
 Output output;
 finally {if(output.capture||output.ocio){void* owned=output.capture;auto* converter=const_cast<OcioConverter*>(output.ocio);output.capture=nullptr;output.ocio=nullptr;
  iferr(auto cleanup=maxon::JobRef::Create([owned,converter]()->maxon::Result<void>{FreeFinalSceneCapture(owned);auto* value=converter;DeleteObj(value);return maxon::OK;}))
   {FeedbackDeferred(FeedbackLevel::Error,"render.capture_cleanup"_s,"Could not queue capture resource cleanup."_s);}
  else cleanup.Enqueue(maxon::JobQueueRef::GetMainThreadQueue());
 }};
 output.vps=vps;output.buffer=vps->render->GetBuffer(VPBUFFER_RGBA,NOTOK);output.alpha=vps->render->GetBuffer(VPBUFFER_ALPHA,NOTOK);
 if(team&&vps->net_server){output.buffer=TeamFrameBuffer(team,false);output.alpha=TeamFrameBuffer(team,true);}
 output.context.document=vps->doc->GetDocumentName().GetString();output.context.epoch=1;
 if(!ValidateAlphaBuffers(output))return RENDERRESULT::FAILED;
 // The native buffer receives associated RGB, never the checker/preview composite.
 // Keep Cinema's Save -> Straight Alpha conversion in the host pipeline.
 FeedbackDeferred(FeedbackLevel::Info,"render.alpha_contract"_s,
  String("Combined associated RGB + separate Float32 alpha; RGB depth=")+String::IntToString(output.buffer->GetBt())+
  String(". Straight Alpha/output encoding are handled by Cinema Save."),output.context);
 FeedbackDeferred(FeedbackLevel::Info,"plugin.identity"_s,String("plugin=" CINECYCLES_BUILD_ID " cycles=" CINECYCLES_CYCLES_SHA " protocol=1 MaterialDesc=6 RenderSettings=1"),output.context);
 client::PathChar directory[16000]{},executable[16384]{};
 Bool workerFound=runtime::ResolveWorkerFolder(directory,16000);
#if defined(_WIN32)
 workerFound=workerFound&&swprintf_s(executable,L"%s\\cinecycles_worker.exe",directory)>=0;
#else
 workerFound=workerFound&&runtime::WorkerExecutablePath(directory,executable,sizeof(executable));
#endif
 if(!workerFound){Fail(output,"render.worker"_s,"Worker folder is not configured. Choose it in Preview."_s);return RENDERRESULT::FAILED;}
 Bytes payload;
 if(!Prepare(output,node,payload))return Cancelled(&output)?RENDERRESULT::USERBREAK:RENDERRESULT::FAILED;
 if(IsTeamSingleFrame(vps))return RunDistributed(output,payload,executable,directory,team);
 client::Options options{};options.executable=executable;options.resources=directory;options.payload=payload.GetFirst();options.payload_size=unsigned(payload.GetCount());
 options.width=output.request.width;options.height=output.request.height;options.revision=1;options.progressive=true;options.incremental=true;options.final_scene=true;options.message_type=delta::kLoad;
 options.required_features=render::kSettingsFeature|render::kFinalFeature|render::kWindowFeature;options.timeout_ms=120000;
 options.cancelled=Cancelled;options.frame=WriteFrame;options.progress=Progress;options.applied=Applied;options.error=WorkerError;options.identity=Identity;options.diagnostic=Diagnostic;options.context=&output;
 const client::Result result=client::Run(options);
 FeedbackDeferred(FeedbackLevel::Info,"render.frame_timing"_s,String("frame=")+String::UIntToString(output.request.frame)+String(" elapsed_ms=")+String::UIntToString(GetTickCount64()-output.started)+String(" first_frame_ms=")+String::UIntToString(output.firstFrame)+String(" result=")+String::IntToString(Int32(result))+String("; worker cleanup completed; see worker lifecycle for VRAM observations"),output.context);
 if(result==client::Result::Ok&&!output.failed){iferr(save_here::Write(output.saver,Int32(output.request.width),Int32(output.request.height),vps->thread)){Fail(output,"save_here.error"_s,String(err.ToString()));return Cancelled(&output)?RENDERRESULT::USERBREAK:RENDERRESULT::FAILED;}auto* bitmap=reinterpret_cast<MultipassBitmap*>(output.buffer);bitmap->SetData(BASEBITMAP_DATA_PROGRESS_FRAME,GeData(Float(1)));bitmap->SetData(BASEBITMAP_DATA_PROGRESS_ACTION,GeData("Cycles complete"_s));return RENDERRESULT::OK;}
 if(output.failed)return RENDERRESULT::FAILED;
 if(result==client::Result::Cancelled)return RENDERRESULT::USERBREAK;
 Fail(output,"render.worker"_s,String("Final worker failed, result=")+String::IntToString(Int32(result)));return RENDERRESULT::FAILED;
}
namespace {
// N9 material preview: res/preview/Shaderball.c4d with the previewed material on every
// tag that uses "Cyclex Preview". Own worker process, no IPR stop, one render at a time.
struct BallOutput {Bool (*cancelled)(void*)=nullptr;void* owner=nullptr;maxon::BaseArray<Float32>* rgba=nullptr;Bool failed=false,frame=false;String error;};
bool BallCancelled(void* p){auto& o=*static_cast<BallOutput*>(p);return o.cancelled&&o.cancelled(o.owner);}
bool BallFrame(void* p,const float* pixels,unsigned width,unsigned height){
 iferr_scope_handler{return false;};auto& o=*static_cast<BallOutput*>(p);if(!pixels)return false;
 o.rgba->Resize(Int(width)*height*4) iferr_return;CopyMem(pixels,o.rgba->GetFirst(),Int(width)*height*4*sizeof(Float32));o.frame=true;return true;}
void BallError(void* p,unsigned code,const char* text,unsigned size){auto& o=*static_cast<BallOutput*>(p);if(code==9||o.failed)return;o.failed=true;o.error=Utf8Text(text,size);}
void BallProgress(void*,unsigned,unsigned){}
bool BallApplied(void*,unsigned long long epoch,unsigned long long scene,unsigned long long revision){return epoch==1&&scene==1&&revision==1;}
maxon::Spinlock g_ballLock;
}
Bool RenderMaterialBall(BaseMaterial* material,Int32 width,Int32 height,Bool (*cancelled)(void*),void* owner,maxon::BaseArray<Float32>& rgba,String& error){
 iferr_scope_handler{error=String(err.ToString());return false;};
 // Main thread: the material clone and scene are owned here and freed there too.
 BaseDocument* doc=nullptr;OcioConverter* ocio=nullptr;void* capture=nullptr;
 finally {
  BaseMaterial* owned=material;
  iferr(auto cleanup=maxon::JobRef::Create([doc,ocio,capture,owned]()->maxon::Result<void>{
   FreeFinalSceneCapture(capture);auto* c=ocio;DeleteObj(c);BaseDocument* d=doc;BaseDocument::Free(d);BaseMaterial* m=owned;BaseMaterial::Free(m);return maxon::OK;})){}
  else cleanup.Enqueue(maxon::JobQueueRef::GetMainThreadQueue());
 };
 if(!material||width<1||height<1||width>2048||height>2048){error="Invalid material preview request."_s;return false;}
 // One preview render at a time; a newer request cancels the waiting older one.
 while(!g_ballLock.AttemptLock()){if(cancelled&&cancelled(owner))return false;GeSleep(20);}
 finally {g_ballLock.Unlock();};
 if(cancelled&&cancelled(owner))return false;
 client::PathChar directory[16000]{},executable[16384]{};
 Bool workerFound=runtime::ResolveWorkerFolder(directory,16000);
#if defined(_WIN32)
 workerFound=workerFound&&swprintf_s(executable,L"%s\\cinecycles_worker.exe",directory)>=0;
#else
 workerFound=workerFound&&runtime::WorkerExecutablePath(directory,executable,sizeof(executable));
#endif
 if(!workerFound){error="Worker folder is not configured."_s;return false;}
 render::Settings settings;render::Job job;job.route=render::PictureViewer;
 job.fullWidth=job.width=unsigned(width);job.fullHeight=job.height=unsigned(height);
 Bytes payload;Bool pending=true;
 const ULONGLONG deadline=GetTickCount64()+30000;
 while(pending){
  if((cancelled&&cancelled(owner))||GetTickCount64()>deadline){if(pending)error="Material preview capture cancelled or timed out."_s;return false;}
  const auto result=maxon::ExecuteOnMainThread([&]()->maxon::Result<Bool>{
   iferr_scope;
   if(!doc){
    Filename file=GeGetPluginResourcePath();file+=Filename("preview"_s);file+=Filename("Shaderball.c4d"_s);
    maxon::String loadError;
    doc=LoadDocument(file,SCENEFILTER::OBJECTS|SCENEFILTER::MATERIALS,nullptr,&loadError);
    if(!doc){error=String("Cannot load ")+file.GetString()+String(": ")+String(loadError);return false;}
    BaseMaterial* placeholder=nullptr;
    for(auto* m=doc->GetFirstMaterial();m;m=m->GetNext())if(m->GetName()=="Cyclex Preview"_s){placeholder=m;break;}
    if(!placeholder){error="Shaderball.c4d has no \"Cyclex Preview\" material."_s;return false;}
    doc->InsertMaterial(material);BaseMaterial* inserted=material;material=nullptr; // the document owns it now
    for(BaseObject* o=doc->GetFirstObject();o;){
     for(BaseTag* t=o->GetFirstTag();t;t=t->GetNext())
      if(t->IsInstanceOf(Ttexture)&&static_cast<TextureTag*>(t)->GetMaterial()==placeholder)static_cast<TextureTag*>(t)->SetMaterial(inserted);
     if(o->GetDown())o=o->GetDown();else{while(o&&!o->GetNext())o=o->GetUp();if(o)o=o->GetNext();}
    }
    RenderData* rd=doc->GetActiveRenderData();
    if(rd){rd->SetParameter(ConstDescIDLevel(RDATA_XRES),GeData(Float(width)),DESCFLAGS_SET::NONE);rd->SetParameter(ConstDescIDLevel(RDATA_YRES),GeData(Float(height)),DESCFLAGS_SET::NONE);}
    for(BaseVideoPost* vp=rd?rd->GetFirstVideoPost():nullptr;vp;vp=vp->GetNext())
     if(vp->GetType()==kCinecyclesRendererId){ReadRenderSettings(vp->GetDataInstanceRef(),false,0,settings);break;}
    // Preview budget: few adaptive samples, no time limit; the scene keeps its denoiser.
    settings.values[render::Samples]=Float32(Min(settings.f(render::Samples),width*height<=128*128?32.0f:64.0f));
    settings.values[render::TimeLimit]=0;
    if(lux::Integer(*doc,DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO){ocio=OcioConverter::Init(doc) iferr_return;}
    if(!doc->ExecutePasses(nullptr,true,true,true,BUILDFLAGS::EXTERNALRENDERER)){error="Cannot evaluate the shader ball scene."_s;return false;}
   }
   return CaptureFinalScene(doc,settings,job,payload,error,ocio,capture,pending);
  },maxon::WAITMODE::RETURN_ON_CANCEL,maxon::Seconds(30));
  Bool ok=false;
  iferr(ok=result){error="Material preview could not run on the main thread."_s;return false;}
  if(!ok){if(error.IsEmpty())error="Material preview capture failed."_s;return false;}
  if(pending)GeSleep(20);
 }
 BallOutput output;output.cancelled=cancelled;output.owner=owner;output.rgba=&rgba;
 client::Options options{};options.executable=executable;options.resources=directory;options.payload=payload.GetFirst();options.payload_size=unsigned(payload.GetCount());
 options.width=job.width;options.height=job.height;options.revision=1;options.progressive=false;options.incremental=true;options.final_scene=true;options.message_type=delta::kLoad;
 options.required_features=render::kSettingsFeature|render::kFinalFeature|render::kWindowFeature;options.timeout_ms=60000;
 options.cancelled=BallCancelled;options.frame=BallFrame;options.progress=BallProgress;options.applied=BallApplied;options.error=BallError;options.context=&output;
 const client::Result result=client::Run(options);
 if(result!=client::Result::Ok||output.failed||!output.frame){
  if(!(cancelled&&cancelled(owner)))error=output.error.IsPopulated()?output.error:String("Material preview worker failed, result=")+String::IntToString(Int32(result));
  return false;
 }
 return true;
}
Bool IsFinalRenderActive(){return InterlockedCompareExchange(&g_finalRenderActive,0,0)!=0;}
RENDERRESULT RenderWithWorker(BaseVideoPost* node,VideoPostStruct* vps){return RenderFinalInternal(node,vps,nullptr);}
RENDERRESULT RenderTeamWithWorker(BaseVideoPost* node,VideoPostStruct* vps,TeamFrame* team){if(vps&&vps->net_server&&!team){FeedbackDeferred(FeedbackLevel::Error,"net.lifecycle"_s,"Missing Team Render server frame context; no local substitution was made."_s);return RENDERRESULT::FAILED;}return RenderFinalInternal(node,vps,team);}

}
