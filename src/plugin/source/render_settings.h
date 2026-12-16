// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "plugin_ids.h"
#include "preview_display.h"
#include "../../shared/render_settings.h"
#include "../../shared/gpu_backend.h"
#include "../res/description/vpcyclex.h"
#include "drendersettings.h"
#include "save_here.h"
namespace cinecycles {
using namespace cinema;
constexpr Int32 kSettingsSchemaId=3000,kDeviceId=CC_DEVICE,kScaleId=CC_PREVIEW_SCALE;
constexpr Int32 kFinalBase=3100,kIprBase=3300,kSettingsGroups=3600;
// Description-only layout IDs. Serialized setting/port/plugin IDs stay unchanged.
constexpr Int32 kTabPaths=4001,kTabDenoising=4002,kTabFilm=4003,kTabPerformance=4005,kTabSystem=4006,kTabMotion=4009;
constexpr Int32 kProfileLayoutBase=4100,kIprQualityGroup=4300;
constexpr Int32 kRenderPvButton=3800,kAdvancedButton=3801,kUnsupportedText=3802,kUnsupportedRows=3830; // +i: System [X] list rows
constexpr Int32 kInteractiveEdgeId=3810,kInteractiveSamplesId=3811,kInputResolutionId=3812,kIprCameraId=3813;
// IPR "Final quality" preview: IPR uses every Final value, IPR-only fields stay stored.
constexpr Int32 kIprUseFinalId=3814;
constexpr Int32 kOptixUnavailableId=3815; // macOS: read-only "OptiX" row, NVIDIA-only denoiser
// IPR-only live update policy per category (0 Live, 1 On Release, 2 Manual). Plugin-side only, never sent to the worker.
constexpr Int32 kLiveGeometryId=3816,kLiveInstancesId=3817,kLiveMaterialsId=3818;
// On Release refresh interval while the mouse stays held (ms, 0 = wait for release). Plugin-side only.
constexpr Int32 kLiveReleaseRefreshId=3819;
inline Int32 SettingId(render::Field f,Bool ipr){if(f==render::Samples)return ipr?CC_PREVIEW_SAMPLES:CC_FINAL_SAMPLES;return (ipr?kIprBase:kFinalBase)+Int32(f);}
// One shared profile (the Final IDs). Only noise/quality fields, as in Blender's
// Viewport vs Render sampling/denoise split, have an explicit IPR-only value.
// Old IPR copies of every other field stay in the container but are not read.
inline Bool IprOnly(render::Field f){
 return f==render::Samples||f==render::Adaptive||f==render::Noise||f==render::MinSamples||
  f==render::Denoise||f==render::DenoiseStart||f==render::DenoiseInputs||f==render::DicingRate||f==render::LightTree;
}
inline BaseVideoPost* FindRenderSettings(BaseDocument* doc){RenderData* rd=doc?doc->GetActiveRenderData():nullptr;for(auto* p=rd?rd->GetFirstVideoPost():nullptr;p;p=p->GetNext())if(p->GetType()==kCinecyclesRendererId)return p;return nullptr;}
inline void InitRenderSettings(BaseContainer& bc){presentation::Write(bc,presentation::Defaults());save_here::Init(bc);bc.SetInt32(kSettingsSchemaId,1);bc.SetInt32(CC_DEVICE,cinema::Int32(cinecycles::backend::kDefault));bc.SetInt32(CC_PREVIEW_SCALE,50);bc.SetInt32(kInteractiveEdgeId,192);bc.SetInt32(kInteractiveSamplesId,4);bc.SetInt32(kInputResolutionId,2);bc.SetInt32(kIprCameraId,0);bc.SetInt32(kLiveReleaseRefreshId,1000);bc.SetBool(kIprUseFinalId,false);for(unsigned profile=0;profile<2;++profile)for(unsigned i=0;i<render::Count;++i){const auto f=render::Field(i);const auto& d=render::definitions[i];const Int32 id=SettingId(f,profile!=0);const Float value=f==render::Samples?(profile?1024:4096):(f==render::DicingRate&&profile?8:d.initial);if(d.type==render::F)bc.SetFloat(id,value);else if(d.type==render::B)bc.SetBool(id,value!=0);else bc.SetInt32(id,Int32(value));}}
// Missing new fields use the pinned core's former effective values, never old disabled placeholders.
// effective=true: what the worker renders (shared profile + IPR-only fields, or all
// Final values when kIprUseFinalId is set). effective=false: the stored profile as-is,
// for UI controls that edit the IPR-only values.
inline Bool ReadRenderSettings(const BaseContainer& bc,Bool ipr,Int32 frame,render::Settings& out,Bool effective=true){
 const Bool asFinal=ipr&&effective&&bc.GetBool(kIprUseFinalId,false);
 const auto fromIpr=[&](render::Field f){return ipr&&!asFinal&&(!effective||IprOnly(f));};
 const Bool iprSamples=fromIpr(render::Samples);
 out=render::Settings();out.values[render::Samples]=Float32(iprSamples&&bc.GetInt32(kSettingsSchemaId,0)==0?32:bc.GetInt32(iprSamples?CC_PREVIEW_SAMPLES:CC_FINAL_SAMPLES,iprSamples?1024:256));
 if(bc.GetInt32(kSettingsSchemaId,0)>=1)for(unsigned i=0;i<render::Count;++i){const auto f=render::Field(i);const auto& d=render::definitions[i];const Int32 id=SettingId(f,fromIpr(f));const GeData* item=bc.GetDataPointer(id);if(item)out.values[i]=Float32(d.type==render::F?bc.GetFloat(id,d.initial):d.type==render::B?(bc.GetBool(id,d.initial!=0)?1:0):bc.GetInt32(id,Int32(d.initial)));}
 if(ipr){out.values[render::TimeLimit]=0;out.values[render::AutoTile]=0;}
 if(out.b(render::AnimatedSeed)){out.values[render::Seed]=Float32((UInt32(out.i(render::Seed))^UInt32(frame)*0x9e3779b9u)&0xffffffu);out.values[render::AnimatedSeed]=0;}
 if(out.values[render::MinBounce]>out.values[render::MaxBounce])out.values[render::MinBounce]=out.values[render::MaxBounce];
 if(out.values[render::TransparentMin]>out.values[render::TransparentBounce])out.values[render::TransparentMin]=out.values[render::TransparentBounce];
 return render::Valid(out);
}
// Host alpha request, as with Cinema's Standard/Redshift renderers: Save > Alpha Channel
// (or Cyclex Save Here enabled with Alpha) makes the camera-visible background
// transparent (Cycles Film Transparent). World lighting stays; Transparent Glass and
// the explicit Film > Transparent Background setting are unchanged. Returns the reason.
enum class HostAlpha {None,Setting,SaveAlphaChannel,SaveHere};
inline HostAlpha ApplyHostAlpha(const BaseContainer* renderData,const BaseVideoPost* firstPost,render::Settings& s){
 if(s.b(render::Transparent))return HostAlpha::Setting;
 HostAlpha reason=HostAlpha::None;
 if(renderData && renderData->GetBool(RDATA_ALPHACHANNEL))reason=HostAlpha::SaveAlphaChannel;
 for(const BaseVideoPost* vp=firstPost;vp && reason==HostAlpha::None;vp=vp->GetNext())
  if(vp->GetType()==kCinecyclesRendererId && !vp->GetBit(BIT_VPDISABLED) &&
     vp->GetDataInstanceRef().GetBool(save_here::Save,false) && vp->GetDataInstanceRef().GetBool(save_here::Alpha,true))
   reason=HostAlpha::SaveHere;
 if(reason!=HostAlpha::None)s.values[render::Transparent]=1;
 return reason;
}
inline HostAlpha ApplyHostAlpha(BaseDocument* doc,render::Settings& s){
 RenderData* rd=doc?doc->GetActiveRenderData():nullptr;
 return ApplyHostAlpha(rd?&rd->GetDataInstanceRef():nullptr,rd?rd->GetFirstVideoPost():nullptr,s);
}
inline const char* HostAlphaName(HostAlpha a){
 return a==HostAlpha::Setting?"Film > Transparent Background":a==HostAlpha::SaveAlphaChannel?"Save > Alpha Channel":
  a==HostAlpha::SaveHere?"Cyclex > Save Here > Alpha":"none (opaque background, alpha = 1)";
}
// Sample count the IPR actually renders. Controls show/edit the stored IPR value;
// with "Final quality" (kIprUseFinalId) the Final sample count is used instead.
inline Int32 EffectiveIprSamples(BaseDocument* doc,Int32 stored){
 auto* p=FindRenderSettings(doc);
 if(!p || !p->GetDataInstanceRef().GetBool(kIprUseFinalId,false))return stored;
 render::Settings s;
 return ReadRenderSettings(p->GetDataInstanceRef(),true,0,s)?s.i(render::Samples):stored;
}
inline Bool ReadDocumentRenderSettings(BaseDocument* doc,Bool ipr,render::Settings& out){
 auto* node=FindRenderSettings(doc);const Int32 frame=doc?doc->GetTime().GetFrame(doc->GetFps()):0;
 Bool ok=false;
 if(node)ok=ReadRenderSettings(node->GetDataInstanceRef(),ipr,frame,out);
 else{BaseContainer defaults;InitRenderSettings(defaults);ok=ReadRenderSettings(defaults,ipr,frame,out);}
 if(ok)ApplyHostAlpha(doc,out);
 return ok;
}
Bool BuildRenderDescription(const GeListNode*,Description*,DESCFLAGS_DESC&);
Bool RegisterRenderCommands();
Bool RequestPictureViewer(BaseDocument*);
Bool RequestTeamRender(BaseDocument*);
constexpr Int32 kTeamButton=3803;
Bool StopPreviewForFinal();
Bool PreviewIsStoppedForFinal();
Bool IsFinalRenderActive();
}
