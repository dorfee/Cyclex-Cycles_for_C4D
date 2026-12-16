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
#include "extra_layout.h"
#include "lux_parameter_access.h"
#include "ddoc.h"
#include "lib_net.h"
#include "team_render.h"
#include "maxon/thread.h"
#include "maxon/job.h"
#include "maxon/parallelfor.h"
#include "maxon/hashmap.h"
#include "../../core/platform/win32_compat.h" // POSIX only; empty on Windows.
namespace cinecycles {
using namespace cinema;
namespace {
volatile LONG g_finalRenderActive=0;
struct Output {
 VideoPostStruct* vps=nullptr;VPBuffer* buffer=nullptr;VPBuffer* alpha=nullptr;
 const OcioConverter* ocio=nullptr;Bool basicNonlinear=false;maxon::StrongRef<presentation::Snapshot> viewSnapshot;client::Handle preparationWait;
 // Save Here > Cinema Save (native): corrections in the Cinema buffer, and Rec.709 -> document render space.
 Bool nativeCorrections=true,toRendering=false;
 save_here::Job saver;
 render::Job request;maxon::BaseArray<Float32> line,alphaLine;
 // Cinema Multi-Pass layers of Cyclex AOVs (nullptr = not shown) and the passes they cover.
 VPBuffer* aovLayer[aov::kCount]{};UInt64 layerMask=0;Bool aovReceived=false;maxon::BaseArray<Float32> aovLine;
 // Light Group / Puzzle Matte planes (after the catalog planes) and their native layers.
 save_here::ExtraLayout extraLayout;VPBuffer* extraLayer[extra::kMaxLightGroups+extra::kMaxMattes]{};
 // Z interpretation selected in the AOV tab.
 Int32 zMode=save_here::DepthAuto;Float zNear=0,zFar=10000;Bool zInvert=false;
 ULONGLONG started=GetTickCount64(),firstFrame=0;unsigned samples=0,total=0;
 FeedbackContext context;Bool failed=false;String error;void* capture=nullptr;
 // OCIO linear -> document rendering space as a 3x3 matrix (row-major), when OcioConverter
 // reproduces it exactly (ToRenderingMatrix). Frame conversion then runs on all cores; the SDK
 // does not document OcioConverter::TransformColor as thread-safe, so without the matrix it stays serial.
 Bool ocioMatrix=false;Float64 toRenderingMatrix[9]{};
 maxon::BaseArray<Float32> frameRgb,frameAlpha; // converted frame, written to the Picture Viewer row by row
 // Warm final worker: the render thread's cancel flag (WriteFrame runs on the session thread then).
 const maxon::AtomicBool* remoteCancel=nullptr;
};
// Linear -> rendering space colour of the Picture Viewer buffer and of colour AOVs.
Vector ToRendering(const Output& o,const Vector& c){
 if(o.ocioMatrix){const Float64* m=o.toRenderingMatrix;return Vector(m[0]*c.x+m[1]*c.y+m[2]*c.z,m[3]*c.x+m[4]*c.y+m[5]*c.z,m[6]*c.x+m[7]*c.y+m[8]*c.z);}
 return o.ocio->TransformColor(c,COLORSPACETRANSFORMATION::OCIO_LINEAR_TO_RENDERING);
}
// OCIO_LINEAR_TO_RENDERING maps one linear space to another: a 3x3 matrix in every config
// Cinema ships. The matrix comes from the basis colours and is used only when it reproduces
// OCIO on probe colours (bright, dark, saturated, out of gamut) to 1e-5 relative; any
// non-linear step in a custom config keeps the exact per-pixel OCIO path.
Bool ToRenderingMatrix(const OcioConverter& ocio,Float64 (&m)[9]){
 const auto map=[&](Float64 r,Float64 g,Float64 b){return ocio.TransformColor(Vector(r,g,b),COLORSPACETRANSFORMATION::OCIO_LINEAR_TO_RENDERING);};
 const Vector zero=map(0,0,0);
 if(Abs(zero.x)>1e-7||Abs(zero.y)>1e-7||Abs(zero.z)>1e-7)return false;
 const Vector columns[3]={map(1,0,0),map(0,1,0),map(0,0,1)};
 for(Int c=0;c<3;++c){m[c]=columns[c].x;m[3+c]=columns[c].y;m[6+c]=columns[c].z;}
 static const Float64 probes[][3]={{0.18,0.18,0.18},{1,0.5,0.25},{0.02,0.7,3.5},{12,2,0.5},{0.001,0.0005,0.002},{0.9,0.05,0.6},{40,35,30}};
 for(const auto& p:probes){
  const Vector exact=map(p[0],p[1],p[2]);
  const Vector linear(m[0]*p[0]+m[1]*p[1]+m[2]*p[2],m[3]*p[0]+m[4]*p[1]+m[5]*p[2],m[6]*p[0]+m[7]*p[1]+m[8]*p[2]);
  const Float64 scale=Max(Float64(1e-3),Max(Abs(exact.x),Max(Abs(exact.y),Abs(exact.z))));
  if(Abs(exact.x-linear.x)>1e-5*scale||Abs(exact.y-linear.y)>1e-5*scale||Abs(exact.z-linear.z)>1e-5*scale)return false;
 }
 return true;
}
String Utf8Text(const char* text,unsigned size){char buffer[4096]{};const unsigned count=size<sizeof(buffer)-1?size:sizeof(buffer)-1;if(text&&count)memcpy(buffer,text,count);return String(buffer,STRINGENCODING::UTF8);}
bool Cancelled(void* p){const auto& o=*static_cast<Output*>(p);if(o.remoteCancel)return o.remoteCancel->Load();return o.vps->thread&&o.vps->thread->TestBreak();}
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
// Staged final scene: next kPartial part after Options::payload (scenes above the 1 GiB single-buffer limit).
bool FinalChunk(void* context,const unsigned char** data,unsigned* size){return NextFinalSceneChunk(static_cast<Output*>(context)->capture,data,size);}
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
// AOV planes (format 3) go directly to native Cinema AOV buffers. No private AOV file writer.
bool WritePasses(void* p,const float* planes,unsigned width,unsigned height){
 iferr_scope_handler{return false;};auto& o=*static_cast<Output*>(p);
 const UInt64 mask=o.request.passes;
 const UInt extraPlanes=extra::Planes(o.extraLayout.spec);
 if(!planes||(!mask&&!extraPlanes)||width!=o.request.width||height!=o.request.height)return false;
 const Int count=Int(width)*height;
 Int offset=0;
 for(UInt i=0;i<aov::kCount;++i){
  if(!(mask&(UInt64(1)<<i)))continue;
  const Int channels=Int(aov::catalog[i].channels);
  if(VPBuffer* layer=o.aovLayer[i]){
   const Int32 cpp=layer->GetCpp();
   if(cpp<1||cpp>4)return false;
   o.aovLine.Resize(Int(width)*cpp) iferr_return;
   const Float32 scale=i==1?100.0f:1.0f; // Position: metres -> scene cm (Cinema units)
   // Z: Depth Mode of the AOV tab (Auto normalises to this frame's nearest..farthest surface).
   Float nearCm=o.zNear,farCm=o.zFar;
   if(i==0&&o.zMode==save_here::DepthAuto&&!save_here::ZRange(planes+offset,count,nearCm,farCm)){nearCm=0;farCm=1;}
   for(UInt y=0;y<height;++y){
    for(UInt x=0;x<width;++x){
     const float* source=planes+offset+(Int(y)*width+x)*channels;
     const Float32 z=i==0?save_here::ZValue(source[0],o.zMode,nearCm,farCm,o.zInvert):0.0f;
     for(Int32 c=0;c<cpp;++c){
      Float32 value;
      if(i==0)value=c<3?z:1.0f;                       // Z shown as grey
      else if(c<channels)value=source[c]*scale;
      else if(channels==1&&c<3)value=source[0]*scale; // single-channel data shown as grey
      else value=c==3?1.0f:0.0f;
      o.aovLine[Int(x)*cpp+c]=value;
     }
     // Colour passes follow the Combined buffer's space; data passes (Z, Position, Normal, UV, ...) never.
     if(o.toRendering&&!aov::Data(unsigned(i))&&channels>=3&&cpp>=3){
      Float32* rgb=o.aovLine.GetFirst()+Int(x)*cpp;
      const Vector converted=ToRendering(o,Vector(rgb[0],rgb[1],rgb[2]));
      rgb[0]=Float32(converted.x);rgb[1]=Float32(converted.y);rgb[2]=Float32(converted.z);
     }
    }
    if(!layer->SetLine(Int32(o.request.x),Int32(o.request.y+y),Int32(width),o.aovLine.GetFirst(),32,false))return false;
   }
  }
  offset+=count*channels;
 }
 // Extra planes: RGB (light group = linear colour, puzzle matte = R/G/B coverage), alpha 1.
 for(UInt plane=0;plane<extraPlanes;++plane,offset+=count*3){
  VPBuffer* layer=o.extraLayer[plane];
  if(!layer)continue;
  const Int32 cpp=layer->GetCpp();
  if(cpp<1||cpp>4)return false;
  o.aovLine.Resize(Int(width)*cpp) iferr_return;
  const Bool colour=o.toRendering&&plane<extra::ColorPlanes(o.extraLayout.spec)&&cpp>=3; // light groups, not mattes
  for(UInt y=0;y<height;++y){
   for(UInt x=0;x<width;++x){
    const float* source=planes+offset+(Int(y)*width+x)*3;
    for(Int32 c=0;c<cpp;++c)o.aovLine[Int(x)*cpp+c]=c<3?source[c]:1.0f;
    if(colour){
     Float32* rgb=o.aovLine.GetFirst()+Int(x)*cpp;
     const Vector converted=ToRendering(o,Vector(rgb[0],rgb[1],rgb[2]));
     rgb[0]=Float32(converted.x);rgb[1]=Float32(converted.y);rgb[2]=Float32(converted.z);
    }
   }
   if(!layer->SetLine(Int32(o.request.x),Int32(o.request.y+y),Int32(width),o.aovLine.GetFirst(),32,false))return false;
  }
 }
 o.aovReceived=true;
 return true;
}
bool WriteFrame(void* p,const float* pixels,unsigned width,unsigned height){
 iferr_scope_handler{return false;};auto& o=*static_cast<Output*>(p);
 if(!pixels||width!=o.request.width||height!=o.request.height)return false;
 if(o.saver.enabled){o.saver.raw.Resize(Int(width)*height*4) iferr_return;CopyMem(pixels,o.saver.raw.GetFirst(),Int(width)*height*4*sizeof(Float32));}
 const Int32 channels=o.buffer->GetCpp();
 o.frameRgb.Resize(Int(width)*height*channels) iferr_return;o.frameAlpha.Resize(Int(width)*height) iferr_return;
 if(!o.firstFrame)o.firstFrame=GetTickCount64()-o.started;
 Float32* const rgbFrame=o.frameRgb.GetFirst();Float32* const alphaFrame=o.frameAlpha.GetFirst();
 const auto convertRow=[&o,pixels,width,channels,rgbFrame,alphaFrame](Int row){
  Float32* const rgbRow=rgbFrame+row*Int(width)*channels;Float32* const alphaRow=alphaFrame+row*Int(width);
  for(unsigned x=0;x<width;++x){const float* px=pixels+(UInt64(row)*width+x)*4;const Float a=px[3];Vector color(px[0],px[1],px[2]);
   // Convert associated RGB via straight RGB, then restore association. Save's
   // Straight Alpha remains Cinema's responsibility, not a second conversion.
   // Order: Cycles linear Rec.709 -> IPR corrections (Cinema Save > Corrections) ->
   // document render space (Cinema Save > Buffer Space; GetColorProfileInfo declares it).
   if(o.viewSnapshot){
    const Vector32 straight=o.nativeCorrections?presentation::PrepareStraight(*o.viewSnapshot,px):
     Vector32(px[0],px[1],px[2])*Float32(cinecycles::rgba::InverseAlpha(px[3]));
    color=Vector(straight);
    if(o.toRendering)color=ToRendering(o,color);
    color*=a;
   } else if(o.ocio||o.basicNonlinear){if(a>0)color/=a;else color=Vector(0);
    if(o.ocio)color=ToRendering(o,color);
    else color=Vector(BasicTransformColor(color,COLORSPACETRANSFORMATION::LINEAR_TO_SRGB));color*=a;}
   const Int offset=Int(x)*channels;rgbRow[offset]=Float32(color.x);rgbRow[offset+1]=Float32(color.y);rgbRow[offset+2]=Float32(color.z);
   if(channels==4)rgbRow[offset+3]=Float32(a);alphaRow[x]=Float32(a);
  }
 };
 // Per-pixel OCIO without the matrix stays on this thread (see Output::ocioMatrix).
 const Bool serial=o.ocio&&!o.ocioMatrix&&(o.toRendering||!o.viewSnapshot);
 if(serial){for(Int row=0;row<Int(height);++row){if(Cancelled(p))return false;convertRow(row);}}
 else{
  constexpr Int kRows=8;
  maxon::ParallelFor::Dynamic(Int(0),(Int(height)+kRows-1)/kRows,[&convertRow,height](Int block){
   for(Int row=block*kRows;row<Min(Int(height),(block+1)*kRows);++row)convertRow(row);
  });
  if(Cancelled(p))return false;
 }
 for(unsigned y=0;y<height;++y){if(Cancelled(p))return false;
  if(!o.buffer->SetLine(Int32(o.request.x),Int32(o.request.y+y),Int32(width),rgbFrame+Int(y)*width*channels,32,false))
   return Fail(o,"render.rgba_write"_s,"Cannot write Combined RGB/RGBA to Picture Viewer."_s);
  if(!o.alpha->SetLine(Int32(o.request.x),Int32(o.request.y+y),Int32(width),alphaFrame+Int(y)*width,32,false))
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
   files=String(". Cinema Save > Alpha Channel is off (its file has no alpha); Cyclex Save Here (first Cyclex tab) writes its own RGBA.");
  else files=String(". Save > Alpha Channel is off: Cinema Save files get no alpha.");
  FeedbackDeferred(FeedbackLevel::Info,"render.alpha_source"_s,String("Transparent background: ")+String(HostAlphaName(source))+files,output.context);
 }
 requirements.denoise=settings.b(render::Denoise);requirements.timeLimit=settings.f(render::TimeLimit);requirements.pixels=UInt64(output.request.width)*output.request.height;
 const auto configuredIssue=capability::Validate(requirements);if(configuredIssue!=capability::Issue::None)return Fail(output,"render.unsupported"_s,String(capability::Explain(configuredIssue)));
 output.preparationWait.h=CreateEventW(nullptr,FALSE,FALSE,nullptr);if(!output.preparationWait.h)return false;
 const ULONGLONG captureStart=GetTickCount64(),deadline=captureStart+120000;
 // Small main-thread requests leave it free to process Preview cleanup. No UI
 // pump, StopAllThreads, GeSleep, or worker started before IPR teardown.
 Bool stopped=false,waitReported=false;String lastWaitError;
 const auto preparationCancelled=[&](){return Cancelled(&output)||maxon::JobInterface::IsCurrentJobCancelled();};
 while(!stopped&&!preparationCancelled()&&GetTickCount64()<deadline){
  // RETURN_ON_CANCEL also cancels an unserviced queued request after this short wait.
  // ExecuteOnMainThread joins that request before returning; this capture-free lambda
  // can be retried without leaving callbacks which refer to this render's stack.
  const auto result=maxon::ExecuteOnMainThread([]()->maxon::Result<Bool>{return StopPreviewForFinal();},maxon::WAITMODE::RETURN_ON_CANCEL,maxon::Seconds(1));
  iferr(stopped=result){
   if(preparationCancelled())return Fail(output,"render.cancelled"_s,String("Render preparation cancelled while waiting for the main thread: ")+String(err.ToString()));
   if(!err.IsInstanceOf<maxon::OperationCancelledError>())
    return Fail(output,"render.main_thread"_s,String("Main-thread IPR shutdown request failed; no final worker was started: ")+String(err.ToString()));
   lastWaitError=String(err.ToString());
   if(!waitReported){
    waitReported=true;
    FeedbackDeferred(FeedbackLevel::Info,"render.main_thread_wait"_s,
     String("Main-thread IPR shutdown request did not finish within the short wait; retrying within the 120-second preparation limit. SDK: ")+lastWaitError,output.context);
   }
  }
  if(!stopped)WaitForSingleObject(output.preparationWait.h,20);
 }
 if(preparationCancelled())return Fail(output,"render.cancelled"_s,"Render preparation cancelled while stopping IPR; no final worker was started."_s);
 if(!stopped||GetTickCount64()>=deadline)return Fail(output,"render.main_thread_timeout"_s,
  String("Timed out after 120 seconds waiting for main-thread IPR shutdown; no final worker was started.")+
  (lastWaitError.IsPopulated()?String(" Last SDK error: ")+lastWaitError:String()));
 if(waitReported)FeedbackDeferred(FeedbackLevel::Info,"render.main_thread_wait"_s,"Main-thread IPR shutdown request completed; continuing final render preparation."_s,output.context);
 Bool captured=false,pending=true,colorLogged=false;String lastPending;
 while(pending&&!Cancelled(&output)&&GetTickCount64()<deadline){
 const auto result=maxon::ExecuteOnMainThread([&]()->maxon::Result<Bool>{
  iferr_scope;
  if(Cancelled(&output))return false;
  if(!output.saver.enabled) { save_here::Prepare(output.saver,node,vps,effective.GetBool(RDATA_RENDERREGION)) iferr_return; }
  // Only the native Cinema layers requested for this render need worker planes.
  output.request.passes=output.layerMask;
  if(!render::Valid(output.request))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"The selected AOV passes exceed the final frame transport limit at this resolution; turn some passes off."_s);
  if(!output.viewSnapshot && presentation::HasSettings(node->GetDataInstanceRef())) {
   output.viewSnapshot=presentation::Make(vps->doc,presentation::Read(node->GetDataInstance())) iferr_return;
  }
  if(!output.ocio&&lux::Integer(*vps->doc,DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO){output.ocio=OcioConverter::Init(vps->doc) iferr_return;}
  else {const InitRenderStruct init(vps->doc);output.basicNonlinear=!init.linear_workflow;}
  output.ocioMatrix=output.ocio&&ToRenderingMatrix(*output.ocio,output.toRenderingMatrix);
  {
   const auto& native=node->GetDataInstanceRef();
   output.nativeCorrections=native.GetInt32(save_here::NativeCorrections,save_here::FromIpr)!=save_here::StageOff;
   output.toRendering=output.ocio&&native.GetInt32(save_here::BufferSpace,save_here::BufferDocument)==save_here::BufferDocument;
  }
  if(!colorLogged){colorLogged=true; // which colour path writes the Picture Viewer buffer (see WriteFrame)
   const Bool ocioDoc=lux::Integer(*vps->doc,DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO;
   FeedbackDeferred(FeedbackLevel::Info,"render.color_path"_s,String("document=")+String(ocioDoc?"OCIO":"Basic")+String(" path=")+
    (output.viewSnapshot?String("Cycles Rec.709 -> ")+String(output.nativeCorrections?"IPR corrections":"no corrections")+
      String(output.toRendering?" -> document rendering space":" -> stays linear Rec.709")+String("; view/display supplied as PV profiles"):
     String(output.ocio?"OCIO linear -> rendering space":output.basicNonlinear?"Basic linear -> sRGB (linear workflow off)":"scene linear, no transform"))+
    String(" | PV profiles: rendering=")+String(output.toRendering?"document rendering space":"linear default")+String(", view/display=Cyclex Look")+
    String(" | frame conversion: ")+String(!output.ocio?"all cores":output.ocioMatrix?"OCIO as 3x3 matrix, all cores":"per-pixel OCIO, one thread (config is not a 3x3 matrix)"),output.context);}
  return CaptureFinalScene(vps->doc,settings,output.request,payload,output.error,const_cast<OcioConverter*>(output.ocio),output.capture,pending,&output.extraLayout.spec,!IsTeamSingleFrame(vps));
 },maxon::WAITMODE::RETURN_ON_CANCEL,maxon::Seconds(120));
 // Preparation errors (Save Here / AOV settings, colour setup) carry their own text: show it, not a generic timeout.
 iferr(captured=result){return Fail(output,"render.capture_context"_s,String("Final render preparation failed; no worker was started: ")+String(err.ToString()));}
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
// ---- Warm final worker (RunFinalSession, below the shader ball session) ----------------
// A local Picture Viewer render hands its complete capture to one long-lived worker. The
// worker keeps its process, device, kernels and scene; the next render (an animation frame,
// a re-render) sends only the fields that changed. One request at a time (g_finalRenderActive).
struct FinalRequest
{
 Output* output=nullptr;
 Bytes* payload=nullptr;   // complete capture of this render; its header is rewritten for the worker
 UInt64 passes=0;unsigned extraChannels=0;extra::Spec extra; // fixed per worker process
 maxon::AtomicBool cancel; // render thread: user break -> the revision is cancelled, the worker stays
 maxon::AtomicBool kill;   // render thread: no answer to that cancel within 10 s -> the worker is ended
 client::Handle done;      // manual-reset event; set once, after which the session no longer touches this
 Bool served=false;        // the warm worker rendered it to the last frame
 Bool reused=false;        // ... as a delta in a worker that had rendered before
 client::Result result=client::Result::Ok;
 String error;             // first worker error (code 9, cancellation, excluded)
};
Bool SubmitFinal(FinalRequest& request);   // false: no warm worker (shutdown); render in a one-shot worker
Bool WithdrawFinal(FinalRequest& request); // true: it was still waiting and nobody will touch it
void RetireFinalSession();                 // the warm worker ends at its next idle point
}
static RENDERRESULT RenderFinalInternal(BaseVideoPost* node,VideoPostStruct* vps,TeamFrame* team,const Int32* aovLayers=nullptr){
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
 if(!team&&!vps->net&&aovLayers) {
  // Resolve the native AOV buffers allocated by the renderer. No Post Effects dependency.
  const UInt64 wanted=save_here::MultiPassMask(node->GetDataInstanceRef());
  {const auto& b=node->GetDataInstanceRef();const Int32 mode=b.GetInt32(save_here::AovDepthMode,save_here::DepthAuto);
   output.zMode=mode==save_here::DepthNormalized||mode==save_here::DepthDistance?mode:save_here::DepthAuto;
   output.zNear=b.GetFloat(save_here::AovDepthNear,0);output.zFar=b.GetFloat(save_here::AovDepthFar,10000);output.zInvert=b.GetBool(save_here::AovDepthInvert,false);}
  const Bool cinemaMultiPass=vps->render->GetRenderData().GetBool(RDATA_MULTIPASS_ENABLE);
  String missing;
  for(UInt i=0;i<aov::kCount;++i){
   if(!(wanted&(UInt64(1)<<i)))continue;
   VPBuffer* layer=cinemaMultiPass&&aovLayers[i]!=NOTOK?vps->render->GetBuffer(VPBUFFER_AOV,aovLayers[i]):nullptr;
   if(layer){
    // Naming a Zmultipass node does not name an explicitly allocated AOV bitmap.
    // SDK: VPBuffer and MultipassBitmap represent the same internal render object.
    // SetName supplies the actual layer name used by native PV/save output.
    reinterpret_cast<MultipassBitmap*>(layer)->SetName(save_here::PassName(node->GetDataInstanceRef(),i));
    output.aovLayer[i]=layer;output.layerMask|=UInt64(1)<<i;
   }
   else{if(missing.IsPopulated())missing+=String(", ");missing+=save_here::PassLabel(i);}
  }
  // Light Groups / Puzzle Mattes: same layout as Renderer::AllocateBuffers built from this document.
  save_here::BuildExtra(node->GetDataInstanceRef(),vps->doc,output.extraLayout) iferr_return;
  if(output.extraLayout.groupsTruncated)
   FeedbackDeferred(FeedbackLevel::Warning,"render.light_groups"_s,String("More than ")+String::UIntToString(extra::kMaxLightGroups)+String(" Light Groups; the extra names get no pass."),output.context);
  for(Int plane=0;plane<output.extraLayout.buffers.GetCount();++plane){
   VPBuffer* layer=cinemaMultiPass?vps->render->GetBuffer(VPBUFFER_AOV,output.extraLayout.buffers[plane]):nullptr;
   if(layer){reinterpret_cast<MultipassBitmap*>(layer)->SetName(output.extraLayout.layers[plane]);output.extraLayer[plane]=layer;}
   else if(cinemaMultiPass){if(missing.IsPopulated())missing+=String(", ");missing+=output.extraLayout.layers[plane];}
  }
  if(!extra::Empty(output.extraLayout.spec)&&!cinemaMultiPass){Fail(output,"render.aov_layers"_s,"Cinema Multi-Pass is off. Enable it in Render Settings > Multi-Pass for Light Group / Puzzle Matte layers."_s);return RENDERRESULT::FAILED;}
  if(wanted&&!cinemaMultiPass){Fail(output,"render.aov_layers"_s,"Cinema Multi-Pass is off. Enable it in Render Settings > Multi-Pass, then configure Save > Multi-Pass Image."_s);return RENDERRESULT::FAILED;}
  if(missing.IsPopulated()){Fail(output,"render.aov_layers"_s,String("Cannot allocate native Cinema AOV buffers: ")+missing);return RENDERRESULT::FAILED;}
  if((wanted&1)&&output.zMode==save_here::DepthNormalized&&!(output.zFar>output.zNear)){
   Fail(output,"render.aov_depth"_s,"AOV Z: Maximum Depth must be greater than Minimum Depth."_s);return RENDERRESULT::FAILED;
  }
 }
 // The native buffer receives associated RGB, never the checker/preview composite.
 // Keep Cinema's Save -> Straight Alpha conversion in the host pipeline.
 FeedbackDeferred(FeedbackLevel::Info,"render.alpha_contract"_s,
  String("Combined associated RGB + separate Float32 alpha; RGB depth=")+String::IntToString(output.buffer->GetBt())+
  String(". Straight Alpha/output encoding are handled by Cinema Save."),output.context);
 FeedbackDeferred(FeedbackLevel::Info,"plugin.identity"_s,String("plugin=" CINECYCLES_BUILD_ID " cycles=" CINECYCLES_CYCLES_SHA " protocol=1 MaterialDesc=6 RenderSettings=1"),output.context);
 client::PathChar directory[16000]{},executable[16384]{};
 Bool workerFound=runtime::ResolveWorkerFolder(directory,16000);
#if defined(_WIN32)
 workerFound=workerFound&&swprintf_s(executable,L"%s\\cyclex_worker.exe",directory)>=0;
#else
 workerFound=workerFound&&runtime::WorkerExecutablePath(directory,executable,sizeof(executable));
#endif
 if(!workerFound){Fail(output,"render.worker"_s,"Cyclex worker not found: the plugin folder must contain worker/. Reinstall the complete Cyclex folder."_s);return RENDERRESULT::FAILED;}
 Bytes payload;
 if(!Prepare(output,node,payload))return (Cancelled(&output)||maxon::JobInterface::IsCurrentJobCancelled())?RENDERRESULT::USERBREAK:RENDERRESULT::FAILED;
 if(IsTeamSingleFrame(vps)){RetireFinalSession();return RunDistributed(output,payload,executable,directory,team);}
 client::Result result=client::Result::Ok;
 String route="one-shot worker"_s;Bool rendered=false;
 // Local Picture Viewer render: the warm worker (see FinalRequest). A staged capture (scene
 // above one transport buffer) and Team Render keep the one-shot worker; the warm worker is
 // ended first so its device memory is free.
 const Bool staged=payload.GetCount()>=Int(delta::kHeader)&&(delta::R32(payload.GetFirst()+28)&delta::kPartial)!=0;
 if(!team&&!vps->net&&!staged){
  FinalRequest request;request.output=&output;request.payload=&payload;
  request.passes=output.request.passes;request.extra=output.extraLayout.spec;request.extraChannels=extra::Channels(output.extraLayout.spec);
  request.done.h=CreateEventW(nullptr,TRUE,FALSE,nullptr);
  output.remoteCancel=&request.cancel;
  if(request.done.h&&SubmitFinal(request)){
   ULONGLONG cancelledAt=0;
   for(;;){
    if(WaitForSingleObject(request.done.h,20)==WAIT_OBJECT_0)break;
    const Bool stop=(vps->thread&&vps->thread->TestBreak())||maxon::JobInterface::IsCurrentJobCancelled();
    if(stop&&!request.cancel.Load()){request.cancel.Set(true);cancelledAt=GetTickCount64();if(WithdrawFinal(request))break;}
    if(request.cancel.Load()&&!request.kill.Load()&&GetTickCount64()-cancelledAt>10000)request.kill.Set(true);
   }
   output.remoteCancel=nullptr;
   if(request.cancel.Load()){result=client::Result::Cancelled;rendered=true;route="warm worker (cancelled)"_s;}
   else if(request.served&&!output.failed){rendered=true;route=request.reused?"warm worker (scene delta)"_s:"warm worker (new process)"_s;}
   else{
    // Any failure of the warm path: this frame is rendered again by a one-shot worker, which
    // reports a real scene or device error itself.
    FeedbackDeferred(FeedbackLevel::Info,"render.warm_worker"_s,String("Warm final worker did not finish this frame (result=")+String::IntToString(Int32(request.result))+
     (request.error.IsPopulated()?String(", worker: ")+request.error:String())+(output.error.IsPopulated()?String(", output: ")+output.error:String())+String("); rendering it in a one-shot worker."),output.context);
    output.failed=false;output.error=String();output.firstFrame=0;output.aovReceived=false;
   }
  }
  output.remoteCancel=nullptr;
 }
 else RetireFinalSession();
 if(!rendered){
 client::Options options{};options.executable=executable;options.resources=directory;options.payload=payload.GetFirst();options.payload_size=unsigned(payload.GetCount());
 options.width=output.request.width;options.height=output.request.height;options.revision=1;options.progressive=true;options.foreground=true;options.incremental=true;options.final_scene=true;options.message_type=delta::kLoad;
 options.required_features=render::kSettingsFeature|render::kFinalFeature|render::kWindowFeature;if(output.request.passes||!extra::Empty(output.extraLayout.spec)){options.required_features|=render::kDepthFeature;options.depth=WritePasses;options.passes=output.request.passes;options.extra_channels=extra::Channels(output.extraLayout.spec);}options.timeout_ms=120000;
 options.cancelled=Cancelled;options.frame=WriteFrame;options.progress=Progress;options.applied=Applied;options.error=WorkerError;options.identity=Identity;options.diagnostic=Diagnostic;options.context=&output;options.chunk=FinalChunk;
 result=client::Run(options);
 }
 FeedbackDeferred(FeedbackLevel::Info,"render.frame_timing"_s,String("frame=")+String::UIntToString(output.request.frame)+String(" elapsed_ms=")+String::UIntToString(GetTickCount64()-output.started)+String(" first_frame_ms=")+String::UIntToString(output.firstFrame)+String(" result=")+String::IntToString(Int32(result))+String(" worker=")+route,output.context);
 if(result==client::Result::Ok&&!output.failed&&(output.layerMask||!extra::Empty(output.extraLayout.spec))&&!output.aovReceived){Fail(output,"render.aov_missing"_s,"Worker completed without the requested AOV planes."_s);return RENDERRESULT::FAILED;}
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
// Without a diagnostic sink the client rejects the worker's diagnostic packets as a
// protocol error (result=4); forward them to Feedback like the Final route does.
void BallDiagnostic(void*,const unsigned char* bytes,unsigned size){FeedbackWorkerDiagnostic(bytes,size,"Cyclex material preview");}
maxon::Spinlock g_ballLock;
}
// res/preview/Shaderball.c4d keeps the render device it was saved with (OptiX on
// Windows). On macOS that device does not exist, so the preview uses Metal; Windows
// keeps the document's value unchanged.
static void BallDevice(Bytes& bytes){
#if defined(__APPLE__)
 if(bytes.GetCount()>=24 && delta::R32(bytes.GetFirst()+20)==backend::kOptix)delta::W32(bytes.GetFirst()+20,backend::kMetal);
#else
 (void)bytes;
#endif
}
Bool RenderMaterialBall(BaseMaterial* material,Int32 width,Int32 height,Bool (*cancelled)(void*),void* owner,maxon::BaseArray<Float32>& rgba,String& error,Int32 maxSamples){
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
 workerFound=workerFound&&swprintf_s(executable,L"%s\\cyclex_worker.exe",directory)>=0;
#else
 workerFound=workerFound&&runtime::WorkerExecutablePath(directory,executable,sizeof(executable));
#endif
 if(!workerFound){error="Cyclex worker not found in the plugin folder (worker/)."_s;return false;}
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
    settings.values[render::Samples]=Float32(Min(settings.f(render::Samples),maxSamples>0?Float32(maxSamples):(width*height<=128*128?32.0f:64.0f)));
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
 BallDevice(payload);
 BallOutput output;output.cancelled=cancelled;output.owner=owner;output.rgba=&rgba;
 client::Options options{};options.executable=executable;options.resources=directory;options.payload=payload.GetFirst();options.payload_size=unsigned(payload.GetCount());
 // Same frame layout as the Final route (progressive): the last published frame is the result.
 options.width=job.width;options.height=job.height;options.revision=1;options.progressive=true;options.incremental=true;options.final_scene=true;options.message_type=delta::kLoad;
 options.required_features=render::kSettingsFeature|render::kFinalFeature|render::kWindowFeature;options.timeout_ms=60000;
 options.cancelled=BallCancelled;options.frame=BallFrame;options.progress=BallProgress;options.applied=BallApplied;options.error=BallError;options.diagnostic=BallDiagnostic;options.context=&output;
 const client::Result result=client::Run(options);
 if(result!=client::Result::Ok||output.failed||!output.frame){
  if(!(cancelled&&cancelled(owner)))error=output.error.IsPopulated()?output.error:String("Material preview worker failed, result=")+String::IntToString(Int32(result));
  return false;
 }
 return true;
}
namespace {
// ---- N11 persistent shader ball session ---------------------------------------------
// Mailbox shared with preview providers; the session state below is touched only by the
// session job (client::Run callbacks run on that thread).
struct BallMailbox
{
 maxon::Spinlock lock;
 maxon::BaseArray<maxon::StrongRef<MaterialBallTask>> tasks;
 Int running=0;          // live sessions (persistent workers), at most kBallWorkers
 Int heavyRunning=0;     // sessions busy with a known-heavy material
 maxon::JobQueueRef queue;
 UInt owner=0;
 maxon::AtomicBool shutdown;
};
BallMailbox g_balls;
struct BallSession
{
 maxon::StrongRef<MaterialBallTask> current;
 Bytes payload;            // what the worker receives for the current task
 Bytes full;               // last complete capture: base of the next material-only delta
 UInt64 serial=0;          // render revision (always increasing)
 UInt64 scene=0;           // scene revision of the worker model (epoch stays 1)
 Bool loaded=false;        // a full LoadScene was sent in this worker process
 Float64 idleSince=0,captureMs=0,taskStart=0;
 Bool currentFull=false;   // current task was sent as a full LoadScene
 Bool left=false;          // idle extra session already removed itself from running
 Bool cancelEnd=false;     // ended by a cancelled/superseded revision (code 9), not a failure
 // Main-thread resources: the shader ball document stays loaded for the whole session;
 // per task only its material is swapped. The capture is freed before the next one.
 BaseDocument* doc=nullptr;BaseMaterial* material=nullptr;BaseMaterial* placeholder=nullptr;
 OcioConverter* ocio=nullptr;void* capture=nullptr;
 render::Settings settings;
 Int rendered=0,deltas=0;
};
void FreeBallCapture(BallSession& s)
{
 if(!s.capture) return;
 void* capture=s.capture;s.capture=nullptr;
 iferr(auto cleanup=maxon::JobRef::Create([capture]()->maxon::Result<void>{FreeFinalSceneCapture(capture);return maxon::OK;})){}
 else cleanup.Enqueue(maxon::JobQueueRef::GetMainThreadQueue());
}
void FreeBallResources(BallSession& s)
{
 FreeBallCapture(s);
 if(!s.doc && !s.ocio) return;
 BaseDocument* doc=s.doc;OcioConverter* ocio=s.ocio;
 s.doc=nullptr;s.ocio=nullptr;s.material=nullptr;s.placeholder=nullptr;
 iferr(auto cleanup=maxon::JobRef::Create([doc,ocio]()->maxon::Result<void>{auto* c=ocio;DeleteObj(c);BaseDocument* d=doc;BaseDocument::Free(d);return maxon::OK;})){}
 else cleanup.Enqueue(maxon::JobQueueRef::GetMainThreadQueue());
}
void FinishBall(maxon::StrongRef<MaterialBallTask>& task,Bool ok)
{
 if(!task) return;
 if(task->inHeavyLane){task->inHeavyLane=false;maxon::ScopedLock lock(g_balls.lock);--g_balls.heavyRunning;}
 task->ok=ok && task->rgba.GetCount()==Int(task->width)*task->height*4;
 task->Completed();
 task->done.Set(true);task=nullptr;
}
// A worker error ends the session, but the ball that hit it is not lost: it goes back to
// the front of the queue and the next session (fresh worker, full scene load) renders it.
// Before this, every ball in flight when a delta was rejected ("Stale or unknown material
// socket delta") stayed empty until the user chose Render Material by hand.
void RetryBall(maxon::StrongRef<MaterialBallTask>& task)
{
 if(!task) return;
 if(task->cancelled.Load() || task->retries>=2 || g_balls.shutdown.Load()){FinishBall(task,false);return;}
 if(task->inHeavyLane){task->inHeavyLane=false;maxon::ScopedLock lock(g_balls.lock);--g_balls.heavyRunning;}
 ++task->retries;task->rgba.Reset();
 {
  maxon::ScopedLock lock(g_balls.lock);
  iferr(g_balls.tasks.Insert(0,task)){task->done.Set(true);}
 }
 task=nullptr;
}
maxon::StrongRef<MaterialBallTask> PopBall()
{
 maxon::ScopedLock lock(g_balls.lock);
 for(Int i=g_balls.tasks.GetCount()-1;i>=0;--i)
  if(g_balls.tasks[i]->cancelled.Load() || g_balls.shutdown.Load())
  {g_balls.tasks[i]->done.Set(true);g_balls.tasks.Erase(i) iferr_ignore("bounded erase");}
 // FIFO with a heavy lane: materials whose last render was slow (learned, no graph walk)
 // never hold back light ones. While light work is queued, at most one session renders a
 // heavy ball; with only heavy work left, every session may take one. Interactive requests
 // go first, then the active scene (RankBalls); other open scenes only when it is done.
 Int light=-1,heavy=-1;
 for(Int i=0;i<g_balls.tasks.GetCount();++i) if(g_balls.tasks[i]->urgent){light=i;break;}
 if(light>=0)
 {
  maxon::StrongRef<MaterialBallTask> task=g_balls.tasks[light];
  g_balls.tasks.Erase(light) iferr_ignore("bounded pop");
  if(task->heavy){task->inHeavyLane=true;++g_balls.heavyRunning;}
  return task;
 }
 for(Int pass=0;pass<2 && light<0 && heavy<0;++pass)
  for(Int i=0;i<g_balls.tasks.GetCount() && (light<0 || heavy<0);++i)
  {
   if(pass==0 && g_balls.tasks[i]->otherDocument.Load()) continue;
   if(g_balls.tasks[i]->heavy){if(heavy<0) heavy=i;}
   else if(light<0) light=i;
  }
 Int pick=-1;
 if(light<0) pick=heavy;
 else if(heavy>=0 && heavy<light && g_balls.heavyRunning==0) pick=heavy;
 else pick=light;
 if(pick<0) return maxon::StrongRef<MaterialBallTask>();
 maxon::StrongRef<MaterialBallTask> task=g_balls.tasks[pick];
 g_balls.tasks.Erase(pick) iferr_ignore("bounded pop");
 if(task->heavy){task->inHeavyLane=true;++g_balls.heavyRunning;}
 return task;
}
// Before each pop, on the main thread: mark balls that belong to another open scene (they
// wait behind the active one) and drop those whose material or document is gone (closed
// scene), so a background document can no longer hold back the visible thumbnails.
void RankBalls()
{
 iferr_scope_handler{return;};
 // Owned by the lambda too: after a timeout the main-thread job may still run.
 struct List {maxon::BaseArray<maxon::StrongRef<MaterialBallTask>> tasks;};
 maxon::StrongRef<List> list=NewObj(List) iferr_return;
 {
  maxon::ScopedLock lock(g_balls.lock);
  for(const auto& t:g_balls.tasks) if(!t->urgent && !t->cancelled.Load()) {list->tasks.Append(t) iferr_return;}
 }
 if(list->tasks.IsEmpty()) return;
 const auto result=maxon::ExecuteOnMainThread([list]()->maxon::Result<void>{
  const BaseDocument* active=GetActiveDocument();
  for(const auto& t:list->tasks)
  {
   const BaseDocument* owner=t->Document();
   if(!owner) t->cancelled.Set(true);
   else t->otherDocument.Set(owner!=active);
  }
  return maxon::OK;
 },maxon::WAITMODE::RETURN_ON_CANCEL,maxon::Seconds(1));
 iferr(result){} // ranking is advisory: on a timeout the previous marks stay
}
UInt32 BallR32(const UChar* p){return UInt32(p[0])|UInt32(p[1])<<8|UInt32(p[2])<<16|UInt32(p[3])<<24;}
UInt64 BallR64(const UChar* p){return UInt64(BallR32(p))|UInt64(BallR32(p+4))<<32;}
void BallW32(UChar* p,UInt32 v){for(Int i=0;i<4;++i)p[i]=UChar(v>>(i*8));}
void BallW64(UChar* p,UInt64 v){for(Int i=0;i<8;++i)p[i]=UChar(v>>(i*8));}
struct BallField {UInt32 kindField=0;UInt64 id=0;Int offset=0;UInt32 size=0;};
// Lists the operations of a complete transaction (header 64 bytes, 16-byte op headers).
Bool BallFields(const Bytes& t,maxon::BaseArray<BallField>& out)
{
 iferr_scope_handler{return false;};
 out.Reset();
 if(t.GetCount()<64) return false;
 const UChar* p=t.GetFirst();const UInt32 count=BallR32(p+56);Int cursor=64;
 for(UInt32 i=0;i<count;++i)
 {
  if(cursor+16>t.GetCount()) return false;
  BallField f;f.kindField=BallR32(p+cursor);f.size=BallR32(p+cursor+4);f.id=BallR64(p+cursor+8);f.offset=cursor+16;
  if(f.offset+Int(f.size)>t.GetCount()) return false;
  out.Append(f) iferr_return;cursor=f.offset+f.size;
 }
 return true;
}
// Material-only update: fields that are new or changed since the previous complete
// capture, plus field-0 tombstones for entities that disappeared (the old material).
// Geometry, lights and camera are identical between balls, so they are not resent.
Bool BallDelta(BallSession& s,const Bytes& next,Bytes& out)
{
 iferr_scope_handler{return false;};
 maxon::BaseArray<BallField> before,after;
 if(!BallFields(s.full,before) || !BallFields(next,after)) return false;
 const auto same=[](const BallField& a,const BallField& b){return a.kindField==b.kindField&&a.id==b.id;};
 out.Reset();
 out.Resize(64) iferr_return;
 CopyMem(next.GetFirst(),out.GetFirst(),64);
 UInt32 count=0;
 const auto append=[&](UInt32 kindField,UInt64 id,const UChar* value,UInt32 size)->maxon::Result<void>
 {
  iferr_scope;
  const Int at=out.GetCount();
  out.Resize(at+16+size) iferr_return;
  BallW32(out.GetFirst()+at,kindField);BallW32(out.GetFirst()+at+4,size);BallW64(out.GetFirst()+at+8,id);
  if(size) CopyMem(value,out.GetFirst()+at+16,size);
  ++count;return maxon::OK;
 };
 for(const auto& a:after)
 {
  const BallField* b=nullptr;
  for(const auto& c:before) if(same(a,c)){b=&c;break;}
  if(b && b->size==a.size && (a.size==0 || memcmp(s.full.GetFirst()+b->offset,next.GetFirst()+a.offset,a.size)==0)) continue;
  append(a.kindField,a.id,next.GetFirst()+a.offset,a.size) iferr_return;
 }
 for(const auto& b:before)
 {
  if((b.kindField>>16)!=0 || b.size!=4 || BallR32(s.full.GetFirst()+b.offset)==0) continue; // active words only
  Bool present=false;
  for(const auto& a:after) if(same(a,b)){present=true;break;}
  if(present) continue;
  const UChar zero[4]={0,0,0,0};
  append(b.kindField,b.id,zero,4) iferr_return;
 }
 UChar* h=out.GetFirst();
 BallW32(h+28,0);              // flags: incremental update
 BallW64(h+32,1);              // epoch of this worker process
 BallW64(h+40,s.scene);        // base = current worker model
 BallW64(h+48,count?s.scene+1:s.scene);
 BallW32(h+56,count);BallW32(h+60,0);
 return true;
}
// Main-thread capture of res/preview/Shaderball.c4d with this task material.
Bool CaptureBall(BallSession& s,MaterialBallTask& task)
{
 const Float64 started=GeGetMilliSeconds();
 FreeBallCapture(s);
 render::Job job;job.route=render::PictureViewer;
 job.fullWidth=job.width=unsigned(task.width);job.fullHeight=job.height=unsigned(task.height);
 Bytes capture;Bool pending=true,swapped=false;String error;
 const Float64 deadline=GeGetMilliSeconds()+30000;
 while(pending){
  if(task.cancelled.Load()||g_balls.shutdown.Load()||GeGetMilliSeconds()>deadline) return false;
  const auto result=maxon::ExecuteOnMainThread([&]()->maxon::Result<Bool>{
   iferr_scope;
   if(!s.doc){
    Filename file=GeGetPluginResourcePath();file+=Filename("preview"_s);file+=Filename("Shaderball.c4d"_s);
    maxon::String loadError;
    s.doc=LoadDocument(file,SCENEFILTER::OBJECTS|SCENEFILTER::MATERIALS,nullptr,&loadError);
    if(!s.doc){error=String("Cannot load ")+file.GetString()+String(": ")+String(loadError);return false;}
    for(auto* m=s.doc->GetFirstMaterial();m;m=m->GetNext())if(m->GetName()=="Cyclex Preview"_s){s.placeholder=m;break;}
    if(!s.placeholder){error="Shaderball.c4d has no Cyclex Preview material."_s;return false;}
    s.material=s.placeholder;
    RenderData* rd=s.doc->GetActiveRenderData();
    for(BaseVideoPost* vp=rd?rd->GetFirstVideoPost():nullptr;vp;vp=vp->GetNext())
     if(vp->GetType()==kCinecyclesRendererId){ReadRenderSettings(vp->GetDataInstanceRef(),false,0,s.settings);break;}
    s.settings.values[render::TimeLimit]=0;
    if(lux::Integer(*s.doc,DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO){s.ocio=OcioConverter::Init(s.doc) iferr_return;}
   }
   if(!swapped){
    BaseMaterial* material=task.CloneMaterial();
    if(!material){error="Material is no longer available."_s;return false;}
    s.doc->InsertMaterial(material);
    for(BaseObject* o=s.doc->GetFirstObject();o;){
     for(BaseTag* t=o->GetFirstTag();t;t=t->GetNext())
      if(t->IsInstanceOf(Ttexture)&&static_cast<TextureTag*>(t)->GetMaterial()==s.material)static_cast<TextureTag*>(t)->SetMaterial(material);
     if(o->GetDown())o=o->GetDown();else{while(o&&!o->GetNext())o=o->GetUp();if(o)o=o->GetNext();}
    }
    if(s.material!=s.placeholder){s.material->Remove();BaseMaterial::Free(s.material);}
    s.material=material;swapped=true;
    RenderData* rd=s.doc->GetActiveRenderData();
    if(rd){rd->SetParameter(ConstDescIDLevel(RDATA_XRES),GeData(Float(task.width)),DESCFLAGS_SET::NONE);rd->SetParameter(ConstDescIDLevel(RDATA_YRES),GeData(Float(task.height)),DESCFLAGS_SET::NONE);}
    if(!s.doc->ExecutePasses(nullptr,true,true,true,BUILDFLAGS::EXTERNALRENDERER)){error="Cannot evaluate the shader ball scene."_s;return false;}
   }
   render::Settings settings=s.settings;
   // Thumbnails: 16 samples plus the scene denoiser; larger previews 32.
   settings.values[render::Samples]=Float32(Min(settings.f(render::Samples),task.width*task.height<=128*128?16.0f:32.0f));
   // A 90-512 px ball never needs full-resolution maps: Cycles downsizes on load (VRAM, upload).
   settings.values[render::TextureLimit]=256;
   {const BaseDocument* ownerDocument=task.Document();SetBallImageDirectory(ownerDocument?ownerDocument->GetDocumentPath():Filename());}
   finally {SetBallImageDirectory(Filename());};
   return CaptureFinalScene(s.doc,settings,job,capture,error,s.ocio,s.capture,pending);
  },maxon::WAITMODE::RETURN_ON_CANCEL,maxon::Seconds(30));
  Bool ok=false;
  iferr(ok=result){error="Material preview could not run on the main thread."_s;ok=false;}
  if(!ok){if(error.IsPopulated())FeedbackDeferred(FeedbackLevel::Info,"preview.material"_s,String("Shader ball capture failed: ")+error);return false;}
  if(pending)GeSleep(5);
 }
 s.captureMs+=GeGetMilliSeconds()-started;
 if(capture.GetCount()<64) return false;
 BallDevice(capture);
 ++s.serial;
 if(s.loaded)
 {
  if(!BallDelta(s,capture,s.payload)) return false;
  BallW64(s.payload.GetFirst(),s.serial);
  s.scene=BallR64(s.payload.GetFirst()+48);++s.deltas;
 }
 else
 {
  // First ball of this worker process: complete LoadScene, epoch 1, scene == render.
  iferr(s.payload.CopyFrom(capture)) return false;
  s.scene=s.serial;
  BallW64(s.payload.GetFirst(),s.serial);BallW64(s.payload.GetFirst()+32,1);
  BallW64(s.payload.GetFirst()+40,0);BallW64(s.payload.GetFirst()+48,s.scene);
 }
 iferr(s.full.CopyFrom(capture)) return false;
 return true;
}
bool SessionCancelled(void*){return g_balls.shutdown.Load();}
bool SessionChanged(void* p){auto& s=*static_cast<BallSession*>(p);return g_balls.shutdown.Load()||(s.current&&s.current->cancelled.Load());}
bool SessionNext(void* p,client::Options& o)
{
 auto& s=*static_cast<BallSession*>(p);
 FinishBall(s.current,false); // superseded/cancelled revision never published a result
 for(;;)
 {
  if(g_balls.shutdown.Load()) return false;
  if(!MaterialBallsMayRender()) return false; // CPU round first; the session loop polls again
  if(s.rendered>=150) return false;          // recycle: SessionFinished ends this worker
  RankBalls();
  maxon::StrongRef<MaterialBallTask> task=PopBall();
  if(!task) return false;
  s.taskStart=GeGetMilliSeconds();
  if(!CaptureBall(s,*task)){FinishBall(task,false);continue;}
  const Bool full=!s.loaded;
  s.loaded=true;s.current=task;s.currentFull=full;
  o.payload=s.payload.GetFirst();o.payload_size=unsigned(s.payload.GetCount());
  o.width=unsigned(task->width);o.height=unsigned(task->height);o.revision=s.serial;
  o.incremental=true;o.message_type=full?delta::kLoad:delta::kUpdate;
  return true;
 }
}
bool SessionFrame(void* p,const float* pixels,unsigned width,unsigned height,unsigned long long revision)
{
 iferr_scope_handler{return false;};
 auto& s=*static_cast<BallSession*>(p);
 if(!pixels||!s.current||revision!=s.serial||Int32(width)!=s.current->width||Int32(height)!=s.current->height) return true;
 s.current->rgba.Resize(Int(width)*height*4) iferr_return;
 CopyMem(pixels,s.current->rgba.GetFirst(),Int(width)*height*4*sizeof(Float32));
 return true;
}
bool SessionEndRevision(void* p)
{
 auto& s=*static_cast<BallSession*>(p);
 // The first ball of a worker includes scene load and device warm-up: not a material cost.
 if(s.current){++s.rendered;s.current->renderMs=s.currentFull?0:GeGetMilliSeconds()-s.taskStart;FinishBall(s.current,true);}
 s.idleSince=GeGetMilliSeconds();
 return true;
}
bool SessionFinished(void* p)
{
 auto& s=*static_cast<BallSession*>(p);
 if(g_balls.shutdown.Load()) return true;
 if(s.current) return false;
 // Recycle the worker every 150 balls: caps any device-memory growth (VRAM OOM seen
 // with three workers); the session loop restarts a fresh one while work remains.
 if(s.rendered>=150) return true;
 maxon::ScopedLock lock(g_balls.lock);
 if(!g_balls.tasks.IsEmpty()) return false;
 const Float64 idle=GeGetMilliSeconds()-s.idleSince;
 // Extra workers leave after 30 s idle and leave the count at once (under the lock), so
 // exactly one stays warm for 5 min: the next request skips process + OptiX start-up.
 if(g_balls.running>1 && idle>30000){--g_balls.running;s.left=true;return true;}
 return g_balls.running<=1 && idle>300000;
}
bool SessionApplied(void* p,unsigned long long epoch,unsigned long long scene,unsigned long long revision)
{auto& s=*static_cast<BallSession*>(p);return epoch==1&&scene==s.scene&&revision==s.serial;}
void SessionError(void* p,unsigned code,const char* text,unsigned size)
{
 auto& s=*static_cast<BallSession*>(p);
 if(code==9){s.cancelEnd=true;return;}
 FeedbackDeferred(FeedbackLevel::Info,"preview.material"_s,String("Shader ball worker: ")+Utf8Text(text,size)+
  String(s.current?" (ball re-queued for a fresh worker)":""));
 RetryBall(s.current);
}
void SessionProgress(void*,unsigned,unsigned,unsigned long long){}
void RunBallSession()
{
 Int failures=0;
 for(;;)
 {
  BallSession s;s.idleSince=GeGetMilliSeconds();
  client::PathChar directory[16000]{},executable[16384]{};
  Bool workerFound=runtime::ResolveWorkerFolder(directory,16000);
#if defined(_WIN32)
  workerFound=workerFound&&swprintf_s(executable,L"%s\\cyclex_worker.exe",directory)>=0;
#else
  workerFound=workerFound&&runtime::WorkerExecutablePath(directory,executable,sizeof(executable));
#endif
  client::Options options{};
  options.executable=executable;options.resources=directory;options.context=&s;
  // Let the instant CPU round go first (150 ms quiet); never blocks for long.
  while(workerFound && !g_balls.shutdown.Load() && !MaterialBallsMayRender()) GeSleep(20);
  if(!workerFound)
   FeedbackDeferred(FeedbackLevel::Info,"preview.material"_s,"Shader ball: Cyclex worker not found in the plugin folder (worker/)."_s);
  else if(SessionNext(&s,options))
  {
   const Float64 started=GeGetMilliSeconds();
   options.progressive=true;options.final_scene=true;options.timeout_ms=60000;
   options.required_features=render::kSettingsFeature|render::kFinalFeature|render::kWindowFeature;
   options.cancelled=SessionCancelled;options.changed=SessionChanged;options.next=SessionNext;
   options.revision_frame=SessionFrame;options.end_revision=SessionEndRevision;options.finished=SessionFinished;
   options.applied=SessionApplied;options.error=SessionError;options.diagnostic=BallDiagnostic;
   options.revision_progress=SessionProgress;
   const client::Result result=client::Run(options);
   FeedbackDeferred(FeedbackLevel::Info,"preview.material.session"_s,String("Shader ball session ended: balls=")+String::IntToString(s.rendered)+
    String(" seconds=")+String::FloatToString((GeGetMilliSeconds()-started)/1000.0)+String(" deltas=")+String::IntToString(s.deltas)+String(" capture_ms=")+String::IntToString(Int64(s.captureMs))+String(" result=")+String::IntToString(Int32(result)));
   // A session that only ended on a cancelled revision is not broken; counting it made
   // three quick cancels drop the whole queue (balls missing until Render Material).
   failures=(result==client::Result::Ok||s.rendered||s.cancelEnd)?0:failures+1;
  }
  FinishBall(s.current,false);
  FreeBallResources(s);
  maxon::ScopedLock lock(g_balls.lock);
  const Bool broken=g_balls.shutdown.Load() || !workerFound || failures>=3;
  if(broken || g_balls.tasks.IsEmpty())
  {
   // The last session standing drops what nobody can render any more.
   if(broken && g_balls.running<=1){for(auto& t:g_balls.tasks) t->done.Set(true);g_balls.tasks.Reset();}
   if(!s.left) --g_balls.running; // an idle extra session already left the count
   return;
  }
  if(s.left) ++g_balls.running; // work arrived meanwhile: this session rejoins
 }
}
// ---- Warm final worker ------------------------------------------------------------------
// One worker serves local Picture Viewer renders one after another and stays warm for
// kFinalIdleMs after the last one. The first render of a worker is the complete capture; each
// later one is a delta against the previous complete capture (FinalDelta). What a delta cannot
// express, and a change of the AOV / Light Group set (Cycles creates passes with the Session),
// ends this worker; the request then goes to a new worker as a complete load.
constexpr Float64 kFinalIdleMs=20000;
struct FinalWarm
{
 maxon::Spinlock lock;
 FinalRequest* pending=nullptr; // submitted by the render thread, not taken yet
 Bool running=false;            // a RunFinalSession job is alive
 maxon::JobQueueRef queue;UInt owner=0;
 maxon::AtomicBool shutdown,retire;
};
FinalWarm g_final;
struct FinalSession
{
 FinalRequest* current=nullptr;
 Bytes payload;          // delta sent for the current revision
 Bytes full;             // previous complete capture: base of the next delta
 UInt64 serial=0,scene=0;Bool loaded=false;
 UInt64 passes=0;extra::Spec extra;
 Float64 idleSince=0;Bool retire=false;
 Int rendered=0,deltas=0;
 String ended;           // why this worker stopped taking renders (log)
};
void CompleteFinal(FinalSession& s,Bool served,client::Result result)
{
 FinalRequest* r=s.current;
 if(!r) return;
 s.current=nullptr;
 r->served=served;r->result=result;
 SetEvent(r->done.h); // the render thread owns r again from here on
}
// Changed and new fields of `next` against the previous complete capture, plus presence
// tombstones (field 0 = 0) for entities that disappeared, as BallDelta does; keyed lookups, so
// large scenes stay linear. False with the reason when a delta cannot express the change: the
// worker model only replaces fields, so a field missing from an entity that remains would keep
// its old value.
Bool FinalDelta(FinalSession& s,const Bytes& next,Bytes& out,String& why)
{
 iferr_scope_handler{why=String(err.ToString());return false;};
 maxon::BaseArray<BallField> before,after;
 if(!BallFields(s.full,before)||!BallFields(next,after)){why="unreadable capture"_s;return false;}
 const auto pack=[](const BallField& f,UInt64& key)->Bool{
  const UInt32 kind=f.kindField&0xFFFFu,field=f.kindField>>16;
  if((f.id>>40)!=0||kind>255)return false;
  key=(f.id<<24)|(UInt64(kind)<<16)|field;return true;
 };
 maxon::HashMap<UInt64,Int> previous;
 for(Int i=0;i<before.GetCount();++i){
  UInt64 key=0;if(!pack(before[i],key)){why="entity id out of the delta key range"_s;return false;}
  previous.Insert(key,i) iferr_return;
 }
 maxon::BaseArray<UChar> kept;kept.Resize(before.GetCount()) iferr_return;
 for(Int i=0;i<kept.GetCount();++i)kept[i]=0;
 out.Reset();out.Resize(Int(delta::kHeader)) iferr_return;
 CopyMem(next.GetFirst(),out.GetFirst(),Int(delta::kHeader));
 UInt32 count=0;
 const auto append=[&out,&count](UInt32 kindField,UInt64 id,const UChar* value,UInt32 size)->maxon::Result<void>
 {
  iferr_scope;
  const Int at=out.GetCount();
  out.Resize(at+Int(delta::kOperation)+size) iferr_return;
  BallW32(out.GetFirst()+at,kindField);BallW32(out.GetFirst()+at+4,size);BallW64(out.GetFirst()+at+8,id);
  if(size) CopyMem(value,out.GetFirst()+at+Int(delta::kOperation),size);
  ++count;return maxon::OK;
 };
 for(const auto& a:after){
  UInt64 key=0;if(!pack(a,key)){why="entity id out of the delta key range"_s;return false;}
  if(const Int* at=previous.FindValue(key)){
   kept[*at]=1;const BallField& b=before[*at];
   if(b.size==a.size&&(a.size==0||memcmp(s.full.GetFirst()+b.offset,next.GetFirst()+a.offset,a.size)==0)) continue;
  }
  append(a.kindField,a.id,next.GetFirst()+a.offset,a.size) iferr_return;
 }
 // Entities gone from the new capture: a present one (field 0 == 1) gets its tombstone. Kinds
 // whose field 0 is the presence word; the model drops an object's mesh with its tombstone.
 const auto tombstoned=[](UInt32 kind){return kind==delta::Object||kind==delta::Camera||kind==delta::Material||kind==delta::Light||
  kind==delta::Particle||kind==delta::Curves||kind==delta::Volumes;};
 maxon::HashMap<UInt64,Bool> gone; // (id<<8)|kind
 for(Int i=0;i<before.GetCount();++i){
  const BallField& b=before[i];const UInt32 kind=b.kindField&0xFFFFu,field=b.kindField>>16;
  if(kept[i]||field!=0) continue;
  if(!tombstoned(kind)||b.size!=4){why=String("presence field of kind ")+String::UIntToString(kind)+String(" vanished");return false;}
  gone.Insert((b.id<<8)|kind,true) iferr_return;
  if(BallR32(s.full.GetFirst()+b.offset)==1){const UChar zero[4]={0,0,0,0};append(b.kindField,b.id,zero,4) iferr_return;}
 }
 for(Int i=0;i<before.GetCount();++i){
  const BallField& b=before[i];const UInt32 kind=b.kindField&0xFFFFu,field=b.kindField>>16;
  if(kept[i]||field==0) continue;
  if(gone.FindValue((b.id<<8)|kind)!=nullptr||(kind==delta::Mesh&&gone.FindValue((b.id<<8)|UInt64(delta::Object))!=nullptr)) continue;
  why=String("field ")+String::UIntToString(field)+String(" of kind ")+String::UIntToString(kind)+String(" id ")+String::UIntToString(b.id)+String(" vanished from a kept entity");
  return false;
 }
 UChar* h=out.GetFirst();
 BallW32(h+28,0);              // flags: incremental update
 BallW64(h+32,1);              // epoch of this worker process
 BallW64(h+40,s.scene);        // base = current worker model
 BallW64(h+48,count?s.scene+1:s.scene);
 BallW32(h+56,count);BallW32(h+60,0);
 return true;
}
bool FinalSessionNext(void* p,client::Options& o)
{
 auto& s=*static_cast<FinalSession*>(p);
 CompleteFinal(s,false,client::Result::Cancelled); // a revision left without its last frame was superseded/cancelled
 if(g_final.shutdown.Load()||s.retire) return false;
 FinalRequest* r=nullptr;
 {
  maxon::ScopedLock lock(g_final.lock);
  r=g_final.pending;
  if(!r) return false;
  if(!r->cancel.Load()&&s.loaded&&(r->passes!=s.passes||!extra::Same(r->extra,s.extra)))
  {s.retire=true;s.ended="AOV / Light Group set changed"_s;return false;} // stays pending for a new worker
  g_final.pending=nullptr;
 }
 s.current=r;
 if(r->cancel.Load()){CompleteFinal(s,false,client::Result::Cancelled);return false;}
 Bytes& capture=*r->payload;
 if(capture.GetCount()<Int(delta::kHeader)){CompleteFinal(s,false,client::Result::ProtocolFailed);return false;}
 if(s.loaded){
  String why;
  if(!FinalDelta(s,capture,s.payload,why)){
   // Back to the queue: a new worker loads this capture in full.
   {maxon::ScopedLock lock(g_final.lock);g_final.pending=r;}
   s.current=nullptr;s.retire=true;s.ended=String("no delta: ")+why;return false;
  }
  ++s.serial;
  BallW64(s.payload.GetFirst(),s.serial);s.scene=BallR64(s.payload.GetFirst()+48);++s.deltas;
  r->reused=true;
  o.payload=s.payload.GetFirst();o.payload_size=unsigned(s.payload.GetCount());o.message_type=delta::kUpdate;
 }
 else{
  // First revision of this worker: the capture as it is (render revision 1, epoch 1, scene 1).
  s.serial=BallR64(capture.GetFirst());s.scene=BallR64(capture.GetFirst()+48);
  // Not the single complete transaction CaptureFinalScene builds: the one-shot worker takes it.
  if(s.serial!=1||s.scene!=1||BallR64(capture.GetFirst()+32)!=1){s.ended="unexpected capture header"_s;CompleteFinal(s,false,client::Result::ProtocolFailed);return false;}
  s.passes=r->passes;s.extra=r->extra;s.loaded=true;
  o.payload=capture.GetFirst();o.payload_size=unsigned(capture.GetCount());o.message_type=delta::kLoad;
 }
 // Base of the next delta. Without memory for it this worker renders this frame and then ends.
 iferr(s.full.CopyFrom(capture)){s.retire=true;s.ended="no memory for the delta base"_s;}
 o.width=r->output->request.width;o.height=r->output->request.height;o.revision=s.serial;
 o.passes=r->passes;o.extra_channels=r->extraChannels;
 return true;
}
bool FinalSessionCancelled(void* p){auto& s=*static_cast<FinalSession*>(p);return g_final.shutdown.Load()||(s.current&&s.current->kill.Load());}
bool FinalSessionChanged(void* p){auto& s=*static_cast<FinalSession*>(p);return g_final.shutdown.Load()||(s.current&&s.current->cancel.Load());}
bool FinalSessionFrame(void* p,const float* pixels,unsigned width,unsigned height,unsigned long long revision)
{
 auto& s=*static_cast<FinalSession*>(p);FinalRequest* r=s.current;
 if(!r||revision!=s.serial||r->cancel.Load()) return true;
 return WriteFrame(r->output,pixels,width,height)||r->cancel.Load(); // a write stopped by the user's break ends nothing
}
bool FinalSessionPasses(void* p,const float* planes,unsigned width,unsigned height)
{
 auto& s=*static_cast<FinalSession*>(p);FinalRequest* r=s.current;
 if(!r||r->cancel.Load()) return true;
 return WritePasses(r->output,planes,width,height);
}
void FinalSessionProgress(void* p,unsigned samples,unsigned total){auto& s=*static_cast<FinalSession*>(p);if(s.current)Progress(s.current->output,samples,total);}
bool FinalSessionEnd(void* p)
{
 auto& s=*static_cast<FinalSession*>(p);
 if(s.current){++s.rendered;CompleteFinal(s,true,client::Result::Ok);}
 s.idleSince=GeGetMilliSeconds();
 return true;
}
bool FinalSessionFinished(void* p)
{
 auto& s=*static_cast<FinalSession*>(p);
 if(g_final.shutdown.Load()||s.retire||g_final.retire.Load()) return true;
 if(s.current) return false;
 {maxon::ScopedLock lock(g_final.lock);if(g_final.pending) return false;}
 return GeGetMilliSeconds()-s.idleSince>kFinalIdleMs;
}
bool FinalSessionApplied(void* p,unsigned long long epoch,unsigned long long scene,unsigned long long revision)
{auto& s=*static_cast<FinalSession*>(p);return epoch==1&&scene==s.scene&&revision==s.serial;}
void FinalSessionError(void* p,unsigned code,const char* text,unsigned size)
{
 auto& s=*static_cast<FinalSession*>(p);
 if(code==9||!s.current||s.current->error.IsPopulated()) return;
 s.current->error=Utf8Text(text,size);
}
void FinalSessionIdentity(void* p,const client::PathChar* executable,const char* text,unsigned size,unsigned caps)
{auto& s=*static_cast<FinalSession*>(p);if(s.current)Identity(s.current->output,executable,text,size,caps);}
void FinalSessionDiagnostic(void* p,const unsigned char* bytes,unsigned size)
{auto& s=*static_cast<FinalSession*>(p);if(s.current)Diagnostic(s.current->output,bytes,size);}
void RunFinalSession()
{
 for(;;)
 {
  FinalSession s;s.idleSince=GeGetMilliSeconds();g_final.retire.Set(false);
  client::PathChar directory[16000]{},executable[16384]{};
  Bool workerFound=runtime::ResolveWorkerFolder(directory,16000);
#if defined(_WIN32)
  workerFound=workerFound&&swprintf_s(executable,L"%s\\cyclex_worker.exe",directory)>=0;
#else
  workerFound=workerFound&&runtime::WorkerExecutablePath(directory,executable,sizeof(executable));
#endif
  client::Result result=client::Result::LaunchFailed;
  client::Options options{};
  options.executable=executable;options.resources=directory;options.context=&s;
  if(workerFound&&FinalSessionNext(&s,options))
  {
   const Float64 started=GeGetMilliSeconds();
   options.progressive=true;options.foreground=true;options.final_scene=true;options.incremental=true;options.timeout_ms=120000;
   // The pass set is fixed per worker; kDepthFeature is negotiated once for any later AOV frame.
   options.required_features=render::kSettingsFeature|render::kFinalFeature|render::kWindowFeature|render::kDepthFeature;
   options.cancelled=FinalSessionCancelled;options.changed=FinalSessionChanged;options.next=FinalSessionNext;
   options.revision_frame=FinalSessionFrame;options.depth=FinalSessionPasses;options.progress=FinalSessionProgress;
   options.end_revision=FinalSessionEnd;options.finished=FinalSessionFinished;options.applied=FinalSessionApplied;
   options.error=FinalSessionError;options.identity=FinalSessionIdentity;options.diagnostic=FinalSessionDiagnostic;
   result=client::Run(options);
   FeedbackDeferred(FeedbackLevel::Info,"render.warm_worker"_s,String("Warm final worker ended: renders=")+String::IntToString(s.rendered)+
    String(" deltas=")+String::IntToString(s.deltas)+String(" seconds=")+String::FloatToString((GeGetMilliSeconds()-started)/1000.0)+
    String(" result=")+String::IntToString(Int32(result))+(s.ended.IsPopulated()?String(" reason=")+s.ended:String()));
  }
  // A revision still in flight did not reach its last frame: that render uses a one-shot worker.
  CompleteFinal(s,false,result==client::Result::Ok?client::Result::WorkerFailed:result);
  maxon::ScopedLock lock(g_final.lock);
  if(!workerFound&&g_final.pending){FinalRequest* r=g_final.pending;g_final.pending=nullptr;r->served=false;r->result=client::Result::LaunchFailed;SetEvent(r->done.h);}
  if(g_final.shutdown.Load()||!g_final.pending){g_final.running=false;return;}
  // A request is waiting (it arrived as this worker ended, or this worker could not take it):
  // a new worker loads it in full.
 }
}
Bool SubmitFinal(FinalRequest& request)
{
 iferr_scope_handler{return false;};
 maxon::ScopedLock lock(g_final.lock);
 if(g_final.shutdown.Load()||g_final.pending) return false;
 if(!g_final.running)
 {
  if(!g_final.queue)
  {
   UInt owner=0;
   const auto queue=maxon::JobQueueRef::Create(maxon::JOBQUEUETYPE::LOWPRIORITY,1,maxon::JOBQUEUEMODE::DEFAULT,"Cyclex final worker",&owner) iferr_return;
   g_final.queue=queue;g_final.owner=owner;
  }
  auto job=maxon::JobRef::Create([]()->maxon::Result<void>{RunFinalSession();return maxon::OK;}) iferr_return;
  g_final.pending=&request;g_final.running=true;
  job.Enqueue(g_final.queue.GetPointer());
  return true;
 }
 g_final.pending=&request;
 return true;
}
Bool WithdrawFinal(FinalRequest& request)
{
 maxon::ScopedLock lock(g_final.lock);
 if(g_final.pending!=&request) return false;
 g_final.pending=nullptr;
 return true;
}
void RetireFinalSession(){g_final.retire.Set(true);}
void ShutdownFinalSession()
{
 g_final.shutdown.Set(true);
 maxon::JobQueueRef queue;UInt owner=0;
 {maxon::ScopedLock lock(g_final.lock);queue=g_final.queue;owner=g_final.owner;g_final.queue=nullptr;}
 if(queue) queue.CancelAndWait(owner);
}
}
maxon::Result<void> SubmitMaterialBall(const maxon::StrongRef<MaterialBallTask>& task)
{
 iferr_scope;
 maxon::ScopedLock lock(g_balls.lock);
 if(g_balls.shutdown.Load()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Plugin is shutting down."_s);
 if(task->urgent){g_balls.tasks.Insert(0,task) iferr_return;} // interactive (Node Editor) first
 else {g_balls.tasks.Append(task) iferr_return;}
 // Up to three warm workers share the queue: a 90 px ball barely loads the GPU, so the
 // per-ball overhead (sync, denoise, IPC) overlaps. One more worker per waiting backlog.
 constexpr Int kBallWorkers=3;
 if(g_balls.running>=kBallWorkers || (g_balls.running>0 && g_balls.tasks.GetCount()<=g_balls.running)) return maxon::OK;
 if(!g_balls.queue)
 {
  UInt owner=0;
  const auto queue=maxon::JobQueueRef::Create(maxon::JOBQUEUETYPE::LOWPRIORITY,kBallWorkers,maxon::JOBQUEUEMODE::DEFAULT,"Cyclex shader balls",&owner) iferr_return;
  g_balls.queue=queue;g_balls.owner=owner;
 }
 auto job=maxon::JobRef::Create([]()->maxon::Result<void>{RunBallSession();return maxon::OK;}) iferr_return;
 ++g_balls.running;
 job.Enqueue(g_balls.queue.GetPointer());
 return maxon::OK;
}
// Plugin shutdown: the shader ball workers and the warm final worker.
void ShutdownMaterialBallSession()
{
 ShutdownFinalSession();
 g_balls.shutdown.Set(true);
 maxon::JobQueueRef queue;UInt owner=0;
 {maxon::ScopedLock lock(g_balls.lock);queue=g_balls.queue;owner=g_balls.owner;g_balls.queue=nullptr;}
 if(queue) queue.CancelAndWait(owner);
}
Bool IsFinalRenderActive(){return InterlockedCompareExchange(&g_finalRenderActive,0,0)!=0;}
RENDERRESULT RenderWithWorker(BaseVideoPost* node,VideoPostStruct* vps,const Int32* aovLayers){return RenderFinalInternal(node,vps,nullptr,aovLayers);}
RENDERRESULT RenderTeamWithWorker(BaseVideoPost* node,VideoPostStruct* vps,TeamFrame* team){if(vps&&vps->net_server&&!team){FeedbackDeferred(FeedbackLevel::Error,"net.lifecycle"_s,"Missing Team Render server frame context; no local substitution was made."_s);return RENDERRESULT::FAILED;}return RenderFinalInternal(node,vps,team);}

}
