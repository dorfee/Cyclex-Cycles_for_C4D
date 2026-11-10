// SPDX-License-Identifier: GPL-3.0-or-later
// Native VideoPost/description/token/image encoder adapter. No private UI/codecs.
#include "save_here.h"
#include "image_output.h"
#include "../../shared/aov.h"
#include "../../core/worker_client.h"
#include "maxon/utilities/undef_win_macros.h"
#include "lib_token.h"
#include "customgui_filename.h"
#include "feedback.h"
namespace cinecycles::save_here {
namespace {
String Chain(const BaseContainer& b,const BaseContainer* common) {
 const auto look=presentation::Read(common);
 const Bool linear=OutputMode(b)==OutputLinear;
 const String color=linear?String("Scene Linear: OCIO rendering space (e.g. ACEScg) or Linear Rec.709, no view"):
  (look.display&&look.tone&&b.GetBool(Display,true)&&b.GetBool(Tone,true)?String("Common View"):String("Tonemap OFF"))+String(" -> ")+
  (look.display&&b.GetBool(Display,true)?String("Common Display"):String("Linear"));
 return String("Scene Linear -> ")+(look.corrections&&b.GetBool(Corrections,true)?String("Common Corrections"):String("Corrections OFF"))+
  String(" -> ")+color+String(" -> ")+
  (b.GetBool(Alpha,true)?(StraightFor(b)?String("Straight RGBA"):
   (b.GetInt32(Format,FILTER_PNG)==FILTER_EXR?String("Associated RGBA (EXR convention)"):String("Associated RGBA"))):String("RGB"))+
  String(" -> ")+(b.GetInt32(Format,FILTER_PNG)==FILTER_PNG?String("PNG "):String("EXR "))+String::IntToString(b.GetInt32(Depth,16))+
  String(" | no checker; no RenderView layers; AOV: Z-Depth only")+(b.GetBool(AovBase,false)?(b.GetInt32(AovDepthMode,DepthDistance)==DepthNormalized?String(" (normalized, _zdepth)"):String(" (distance cm, _zdepth.exr)")):String(" (off)"));
}
#if defined(_WIN32)
maxon::Result<void> NativePath(const Filename& file,wchar_t (&out)[32768]) {
 iferr_scope;maxon::Utf16CharBuffer text;file.GetString().GetUtf16(text) iferr_return;
 if(text.GetCount()>=32768)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
 for(Int i=0;i<text.GetCount();++i){if(text[i]=='$')return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unresolved output token."));out[i]=wchar_t(text[i]);}
 out[text.GetCount()]=0;return maxon::OK;
}
maxon::Result<Filename> Canonical(const Filename& file,const Filename& base) {
 iferr_scope;
 wchar_t source[32768]{},path[32768]{};NativePath(file,source) iferr_return;
 if(!(source[0]&&source[1]==':'&&(source[2]=='\\'||source[2]=='/'))&&!(source[0]=='\\'&&source[1]=='\\')) {
  if(!base.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Use an absolute path for an unsaved document."));
  const Filename resolved=base+file.GetString();NativePath(resolved,source) iferr_return;
 }
 const DWORD count=GetFullPathNameW(source,32768,path,nullptr);
 if(!count||count>=32768)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot resolve output path."));
 return Filename(String(reinterpret_cast<const maxon::Utf16Char*>(path)));
}
#else
// UTF-8 POSIX path; tokens must already be resolved, as on Windows.
maxon::Result<void> NativePath(const Filename& file,char (&out)[32768]) {
 const String text=file.GetString();
 Int32 position=0;
 if(text.FindFirst(String("$"),&position))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unresolved output token."));
 const Int32 size=text.GetCString(out,sizeof(out),STRINGENCODING::UTF8);
 if(size<=0||size>=Int32(sizeof(out))-1)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
 return maxon::OK;
}
// Lexical normalisation like GetFullPathNameW: resolves "." and "..", no symlink or
// existence check (the output file usually does not exist yet).
maxon::Result<Filename> Canonical(const Filename& file,const Filename& base) {
 iferr_scope;
 char source[32768]{};NativePath(file,source) iferr_return;
 if(source[0]!='/') {
  if(!base.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Use an absolute path for an unsaved document."));
  const Filename resolved=base+file.GetString();NativePath(resolved,source) iferr_return;
  if(source[0]!='/')return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot resolve output path."));
 }
 char path[32768]{};Int length=0;
 const char* p=source;
 while(*p) {
  while(*p=='/')++p;
  const char* start=p;while(*p&&*p!='/')++p;
  const Int part=Int(p-start);
  if(!part||(part==1&&start[0]=='.'))continue;
  if(part==2&&start[0]=='.'&&start[1]=='.'){while(length>0&&path[length-1]!='/')--length;if(length>0)--length;continue;}
  if(length+1+part>=Int(sizeof(path)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
  path[length++]='/';memcpy(path+length,start,size_t(part));length+=part;
 }
 if(!length)path[length++]='/';
 path[length]=0;
 String text;text.SetCString(path,length,STRINGENCODING::UTF8);
 return Filename(text);
}
#endif
class Effect final:public VideoPostData {
 INSTANCEOF(Effect,VideoPostData)
public:
 static NodeData* Alloc(){return NewObjClear(Effect);}
 Bool Init(GeListNode* node,Bool clone) override {
  if(!node)return false;if(clone)return true;
  auto& b=static_cast<BaseVideoPost*>(node)->GetDataInstanceRef();
  b.SetBool(Save,true);b.SetInt32(Format,FILTER_PNG);b.SetInt32(Depth,16);
  for(Int32 id:{Alpha,Straight,Corrections,Tone,Display})b.SetBool(id,true);
  b.SetInt32(Output,OutputAuto);
  b.SetInt32(AovDepthMode,DepthDistance);b.SetFloat(AovDepthNear,0);b.SetFloat(AovDepthFar,10000);b.SetBool(AovDepthInvert,false);
  return true;
 }
 Bool GetDDescription(const GeListNode* node,Description* desc,DESCFLAGS_DESC& flags) const override {
  if(!node||!desc||!desc->LoadDescription(node->GetType()))return false;
  if(auto* file=desc->GetParameterI(DescID::Create(DescLevel(File)),nullptr)){file->SetBool(FILENAME_TOKENPOPUP,true);file->SetBool(FILENAME_SAVE,true);}
  for(unsigned i=0;i<aov::kCount;++i){auto item=GetCustomDataTypeDefault(DTYPE_BOOL);
   item.SetString(DESC_NAME,i==0?String("Z-Depth (separate file)"):String("[X] ")+String(aov::catalog[i].name)+String(" — ")+String(aov::catalog[i].requirement));
   item.SetBool(DESC_ANIMATE,false);
   if(!desc->SetParameter(DescID::Create(DescLevel(AovBase+Int32(i),DTYPE_BOOL,0)),item,DescID::Create(DescLevel(AovGroup))))return false;}
  {
   // Z-depth options right after the catalog checkbox group (dynamic, no .res IDs).
   auto mode=GetCustomDataTypeDefault(DTYPE_LONG);mode.SetString(DESC_NAME,String("Z-Depth Mode"));mode.SetBool(DESC_ANIMATE,false);
   BaseContainer cycle;cycle.SetString(DepthDistance,String("Distance (scene cm, EXR32, background 0)"));cycle.SetString(DepthNormalized,String("Normalized 0..1 (Near/Far, beauty format, background 1)"));
   mode.SetContainer(DESC_CYCLE,cycle);
   if(!desc->SetParameter(DescID::Create(DescLevel(AovDepthMode,DTYPE_LONG,0)),mode,DescID::Create(DescLevel(AovGroup))))return false;
   for(Int32 id:{AovDepthNear,AovDepthFar}){auto range=GetCustomDataTypeDefault(DTYPE_REAL);range.SetString(DESC_NAME,String(id==AovDepthNear?"Z-Depth Near":"Z-Depth Far"));
    range.SetInt32(DESC_UNIT,DESC_UNIT_METER);range.SetFloat(DESC_MIN,0);range.SetBool(DESC_ANIMATE,false);
    if(!desc->SetParameter(DescID::Create(DescLevel(id,DTYPE_REAL,0)),range,DescID::Create(DescLevel(AovGroup))))return false;}
   auto invert=GetCustomDataTypeDefault(DTYPE_BOOL);invert.SetString(DESC_NAME,String("Z-Depth Invert (near = white)"));invert.SetBool(DESC_ANIMATE,false);
   if(!desc->SetParameter(DescID::Create(DescLevel(AovDepthInvert,DTYPE_BOOL,0)),invert,DescID::Create(DescLevel(AovGroup))))return false;
  }
  flags|=DESCFLAGS_DESC::LOADED;return SUPER::GetDDescription(node,desc,flags);
 }
 Bool GetDParameter(const GeListNode* node,const DescID& id,GeData& data,DESCFLAGS_GET& flags) const override {
  if(node&&id[0].id==Output&&!static_cast<const BaseVideoPost*>(node)->GetDataInstanceRef().GetDataPointer(Output))
  {data=GeData(Int32(OutputDisplay));flags|=DESCFLAGS_GET::PARAM_GET;return true;} // pre-Output scenes: what OutputMode uses
  if(node&&id[0].id==Summary){const auto* effect=static_cast<const BaseVideoPost*>(node);const auto* renderer=FindRenderSettings(const_cast<BaseDocument*>(effect->GetDocument()));data=GeData(Chain(effect->GetDataInstanceRef(),renderer?renderer->GetDataInstance():nullptr));flags|=DESCFLAGS_GET::PARAM_GET;return true;}
  return SUPER::GetDParameter(node,id,data,flags);
 }
 Bool GetDEnabling(const GeListNode* node,const DescID& id,const GeData&,DESCFLAGS_ENABLE,const BaseContainer*) const override {
  if(!node)return false;const Int32 key=id[0].id;
  if(key==Summary||key==Dither||key==PostEffects||(key>AovBase&&key<AovBase+Int32(aov::kCount)))return false;
  const auto& b=static_cast<const BaseVideoPost*>(node)->GetDataInstanceRef();
  if(key==Save)return true;
  if(!b.GetBool(Save,true))return false;
  // Straight also shapes the RGB file when only Separate Alpha is written.
  if(key==Straight)return (b.GetBool(Alpha,true)||b.GetBool(Separate,false))&&b.GetInt32(Format,FILTER_PNG)!=FILTER_EXR;
  if(key==Tone||key==Display)return OutputMode(b)==OutputDisplay;
  if(key==AovDepthMode)return b.GetBool(AovBase,false);
  if(key==AovDepthNear||key==AovDepthFar||key==AovDepthInvert)return b.GetBool(AovBase,false)&&b.GetInt32(AovDepthMode,DepthDistance)==DepthNormalized;
  return true;
 }
 Bool RenderEngineCheck(const BaseVideoPost*,Int32 renderer) const override{return renderer==kCinecyclesRendererId;}
 VIDEOPOSTINFO GetRenderInfo(BaseVideoPost*) override{return VIDEOPOSTINFO::NONE;}
};
}
Bool Register(){return RegisterVideoPostPlugin(kCyclexSaveHereId,String("Cyclex Save Here"),0,Effect::Alloc,String("vpcyclexsavehere"),0,0);}
maxon::Result<void> Prepare(Job& out,BaseVideoPost* renderer,VideoPostStruct* vps,Bool region) {
 iferr_scope;
 auto* rd=vps->doc->GetActiveRenderData();BaseVideoPost* effect=nullptr;
 for(auto* vp=rd?rd->GetFirstVideoPost():nullptr;vp;vp=vp->GetNext())
  if(vp->GetType()==kCyclexSaveHereId&&!vp->GetBit(BIT_VPDISABLED)&&vp->GetDataInstanceRef().GetBool(Save,true)) {
   if(effect)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Only one enabled Save Here per render is supported."));effect=vp;}
 if(!effect)return maxon::OK;
 const auto& b=effect->GetDataInstanceRef();
 if(vps->net||region)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Save Here currently requires a local full frame; disable the effect for Region/Team Render."));
 if(b.GetBool(Dither)||b.GetBool(PostEffects))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Dithering and RenderView Post Effects are not connected yet."));
 for(unsigned i=1;i<aov::kCount;++i)if(b.GetBool(AovBase+Int32(i)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("AOV export is not connected: ")+String(aov::catalog[i].name));
 out.format=b.GetInt32(Format,FILTER_PNG);out.depth=b.GetInt32(Depth,16);
 if(!((out.format==FILTER_PNG&&(out.depth==8||out.depth==16))||(out.format==FILTER_EXR&&(out.depth==16||out.depth==32))))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Select PNG8/16 or EXR16/32 explicitly."));
 out.separate=b.GetBool(Separate,false);out.alpha=b.GetBool(Alpha,true);out.straight=StraightFor(b);out.overwrite=b.GetBool(Overwrite,false);
 const Filename authored=b.GetFilename(File);
 if(!authored.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Save Here File is empty."));
 const BaseContainer effective=vps->render->GetRenderData();
 const Int32 frame=vps->time.GetFrame(vps->fps);
 const RenderPathData data(vps->doc,rd,&effective,vps->doc->GetTakeData()?vps->doc->GetTakeData()->GetCurrentTake():nullptr,frame);
 Filename target=FilenameConvertTokens(authored,&data);
 // Always append the actual evaluated frame; no sequence overwrite on a static name.
 target.SetSuffix(String());target.SetFile(target.GetFileString()+String(".")+String::IntToString(frame)+(out.format==FILTER_PNG?String(".png"):String(".exr")));
 if(!target.GetDirectory().IsPopulated())target.SetDirectory(vps->doc->GetDocumentPath());
 out.file=Canonical(target,vps->doc->GetDocumentPath()) iferr_return;
 if(!GeFExist(out.file.GetDirectory(),true))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output directory does not exist; create it explicitly."));
 if(GeFExist(out.file)&&!out.overwrite)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output exists; enable Overwrite Existing Files explicitly."));
 if(out.separate) {
  out.alphaFile=out.file;out.alphaFile.SetSuffix(String());out.alphaFile.SetFile(out.alphaFile.GetFileString()+(out.format==FILTER_PNG?String("_alpha.png"):String("_alpha.exr")));
  if(GeFExist(out.alphaFile)&&!out.overwrite)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Separate alpha file exists; enable Overwrite explicitly."));
 }
 out.zdepth=b.GetBool(AovBase,false);
 if(out.zdepth) {
  out.zMode=b.GetInt32(AovDepthMode,DepthDistance)==DepthNormalized?DepthNormalized:DepthDistance;
  out.zNear=b.GetFloat(AovDepthNear,0);out.zFar=b.GetFloat(AovDepthFar,10000);out.zInvert=b.GetBool(AovDepthInvert,false);
  if(out.zMode==DepthNormalized&&!(out.zFar>out.zNear))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Z-Depth Far must be greater than Near."));
  const Bool exr=out.zMode==DepthDistance||out.format==FILTER_EXR;
  out.zFile=out.file;out.zFile.SetSuffix(String());out.zFile.SetFile(out.zFile.GetFileString()+(exr?String("_zdepth.exr"):String("_zdepth.png")));
  if(GeFExist(out.zFile)&&!out.overwrite)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Z-Depth file exists; enable Overwrite explicitly."));
 }
 if(effective.GetBool(RDATA_SAVEIMAGE)) {
  const auto native=effective.GetFilename(RDATA_PATH);
  if(!native.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Native Save has no explicit path; cannot exclude an output collision."));
  const auto nativePath=Canonical(FilenameConvertTokens(native,&data),vps->doc->GetDocumentPath()) iferr_return;
  // Conservative until native filename-numbering parity is accepted: separate directories.
  if(nativePath.GetDirectory().GetString().ToLower()==out.file.GetDirectory().GetString().ToLower())
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Use different directories for Cinema Save and Save Here to exclude filename/alpha collisions."));
 }
 auto options=presentation::Read(renderer->GetDataInstance());
 options.corrections=options.corrections&&b.GetBool(Corrections,true);
 if(OutputMode(b)==OutputLinear) {
  out.look=presentation::MakeSceneLinear(vps->doc,options) iferr_return;
 } else {
  options.tone=options.tone&&b.GetBool(Tone,true);options.display=options.display&&b.GetBool(Display,true);
  if(options.tone&&!options.display)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("A view without its display encoding is not separable with this adapter. Disable Tone Mapping for linear output."));
  out.look=presentation::Make(vps->doc,options) iferr_return;
 }
 out.enabled=true;
 FeedbackContext context;context.document=vps->doc->GetDocumentName().GetString();
 FeedbackDeferred(FeedbackLevel::Info,String("save_here.processing"),Chain(b,renderer->GetDataInstance())+
  String(" | resolved view=")+out.look->viewLabel+String(" display=")+out.look->displayLabel+String(" file=")+out.file.GetString(),context);
 return maxon::OK;
}
maxon::Result<void> Write(Job& job,Int32 w,Int32 h,BaseThread* thread) {
 iferr_scope;if(!job.enabled)return maxon::OK;
 if(!job.look||job.raw.GetCount()!=Int(w)*h*4)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("No complete owned RGBA frame for Save Here."));
 maxon::BaseArray<Vector32> input,converted;input.Resize(w) iferr_return;converted.Resize(w) iferr_return;
 for(Int32 y=0;y<h;++y) {
  if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
  for(Int32 x=0;x<w;++x)input[x]=presentation::PrepareStraight(*job.look,job.raw.GetFirst()+(Int(y)*w+x)*4);
  if(job.look->identity){for(Int32 x=0;x<w;++x)converted[x]=input[x];}
  else job.look->converter.Convert(maxon::ImageConstBuffer(reinterpret_cast<const maxon::Pix*>(input.GetFirst()),maxon::PixelFormats::RGB::F32()),
   maxon::ImageMutableBuffer(reinterpret_cast<maxon::Pix*>(converted.GetFirst()),maxon::PixelFormats::RGB::F32()),w) iferr_return;
  for(Int32 x=0;x<w;++x){auto* p=job.raw.GetFirst()+(Int(y)*w+x)*4;for(Int32 c=0;c<3;++c)p[c]=converted[x][c]*p[3];}
 }
 static volatile LONG sequence=0;
 Filename temporary=job.file;temporary.SetSuffix(String());temporary.SetFile(temporary.GetFileString()+String("_cyclex_part_")+String::UIntToString(UInt64(GetCurrentProcessId()))+String("_")+String::IntToString(Int32(InterlockedIncrement(&sequence)))+(job.format==FILTER_PNG?String(".png"):String(".exr")));
 if(GeFExist(temporary))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Temporary output already exists."));
 Filename alphaTemporary=temporary;alphaTemporary.SetSuffix(String());alphaTemporary.SetFile(alphaTemporary.GetFileString()+(job.format==FILTER_PNG?String("_alpha.png"):String("_alpha.exr")));
 if(job.separate&&GeFExist(alphaTemporary))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Temporary alpha already exists."));
 Bool ownAlpha=false;
 finally {if(GeFExist(temporary))GeFKill(temporary);if(ownAlpha&&GeFExist(alphaTemporary))GeFKill(alphaTemporary);};
 Bool profileAttached=false;
 image_output::Save(job.raw.GetFirst(),w,h,temporary,job.format,job.depth,job.alpha,job.straight&&(job.alpha||job.separate),job.look->viewProfile,thread,&profileAttached) iferr_return;
 if(job.look->viewProfile&&!profileAttached)
  FeedbackDeferred(FeedbackLevel::Warning,String("save_here.profile"),String("The encoder did not accept the output color profile (")+job.look->displayLabel+
   String("); pixels are written in that space without an embedded profile: ")+job.file.GetString());
 if(job.separate){ownAlpha=true;image_output::SaveAlpha(job.raw.GetFirst(),w,h,alphaTemporary,job.format,job.depth,thread) iferr_return;}
 if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
#if defined(_WIN32)
 wchar_t from[32768]{},to[32768]{};NativePath(temporary,from) iferr_return;NativePath(job.file,to) iferr_return;
 if(!MoveFileExW(from,to,job.overwrite?MOVEFILE_REPLACE_EXISTING:0))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot publish output file; the prior destination was retained."));
 if(job.separate) {
  NativePath(alphaTemporary,from) iferr_return;NativePath(job.alphaFile,to) iferr_return;
  if(!MoveFileExW(from,to,job.overwrite?MOVEFILE_REPLACE_EXISTING:0))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Beauty was published, but separate alpha publication failed. This frame is incomplete."));
 }
#else
 // Atomic rename; without Overwrite an existing destination is kept (RENAME_EXCL).
 char from[32768]{},to[32768]{};NativePath(temporary,from) iferr_return;NativePath(job.file,to) iferr_return;
 if(renamex_np(from,to,job.overwrite?0:RENAME_EXCL)!=0)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot publish output file; the prior destination was retained."));
 if(job.separate) {
  NativePath(alphaTemporary,from) iferr_return;NativePath(job.alphaFile,to) iferr_return;
  if(renamex_np(from,to,job.overwrite?0:RENAME_EXCL)!=0)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Beauty was published, but separate alpha publication failed. This frame is incomplete."));
 }
#endif
 if(job.zdepth) {
  // Z-depth AOV: Cycles camera z (worker metres, first sample, background 0).
  if(job.rawDepth.GetCount()!=Int(w)*h)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("No complete Z-depth plane from the worker."));
  maxon::BaseArray<Float32> plane;plane.Resize(Int(w)*h) iferr_return;
  const Float range=job.zFar-job.zNear;
  for(Int i=0;i<plane.GetCount();++i) {
   const Float metres=job.rawDepth[i];
   if(job.zMode==DepthDistance){plane[i]=Float32(metres*100.0);continue;} // scene cm (C4D units)
   Float n=metres>0?(metres*100.0-job.zNear)/range:1.0; // background = far
   n=n<0?0:(n>1?1:n);plane[i]=Float32(job.zInvert?1-n:n);
  }
  const Bool exr=job.zMode==DepthDistance||job.format==FILTER_EXR;
  Filename zTemporary=job.zFile;zTemporary.SetSuffix(String());zTemporary.SetFile(zTemporary.GetFileString()+String("_cyclex_part")+(exr?String(".exr"):String(".png")));
  finally {if(GeFExist(zTemporary))GeFKill(zTemporary);};
  image_output::SaveGray(plane.GetFirst(),w,h,zTemporary,exr?FILTER_EXR:FILTER_PNG,exr?32:(job.depth==8?8:16),thread) iferr_return;
#if defined(_WIN32)
  wchar_t zFrom[32768]{},zTo[32768]{};NativePath(zTemporary,zFrom) iferr_return;NativePath(job.zFile,zTo) iferr_return;
  if(!MoveFileExW(zFrom,zTo,job.overwrite?MOVEFILE_REPLACE_EXISTING:0))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Beauty was published, but the Z-Depth file could not be published."));
#else
  char zFrom[32768]{},zTo[32768]{};NativePath(zTemporary,zFrom) iferr_return;NativePath(job.zFile,zTo) iferr_return;
  if(renamex_np(zFrom,zTo,job.overwrite?0:RENAME_EXCL)!=0)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Beauty was published, but the Z-Depth file could not be published."));
#endif
 }
 return maxon::OK;
}
}
