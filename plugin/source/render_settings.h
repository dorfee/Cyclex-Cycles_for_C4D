// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "plugin_ids.h"
#include "preview_display.h"
#include "../../shared/render_settings.h"
#include "../res/description/vpcinecycles.h"
#include "drendersettings.h"
namespace cinecycles {
using namespace cinema;
constexpr Int32 kSettingsSchemaId=3000,kDeviceId=CC_DEVICE,kScaleId=CC_PREVIEW_SCALE;
constexpr Int32 kFinalBase=3100,kIprBase=3300,kSettingsGroups=3600;
// Description-only layout IDs. Serialized setting/port/plugin IDs stay unchanged.
constexpr Int32 kTabPaths=4001,kTabDenoising=4002,kTabFilm=4003,kTabPerformance=4005,kTabSystem=4006;
constexpr Int32 kProfileLayoutBase=4100,kIprQualityGroup=4300;
constexpr Int32 kRenderPvButton=3800,kAdvancedButton=3801,kUnsupportedText=3802;
constexpr Int32 kInteractiveEdgeId=3810,kInteractiveSamplesId=3811,kInputResolutionId=3812,kIprCameraId=3813;
inline Int32 SettingId(render::Field f,Bool ipr){if(f==render::Samples)return ipr?CC_PREVIEW_SAMPLES:CC_FINAL_SAMPLES;return (ipr?kIprBase:kFinalBase)+Int32(f);}
inline BaseVideoPost* FindRenderSettings(BaseDocument* doc){RenderData* rd=doc?doc->GetActiveRenderData():nullptr;for(auto* p=rd?rd->GetFirstVideoPost():nullptr;p;p=p->GetNext())if(p->GetType()==kCinecyclesRendererId)return p;return nullptr;}
inline void InitRenderSettings(BaseContainer& bc){presentation::Write(bc,presentation::Options());bc.SetInt32(kSettingsSchemaId,1);bc.SetInt32(CC_DEVICE,1);bc.SetInt32(CC_PREVIEW_SCALE,50);bc.SetInt32(kInteractiveEdgeId,192);bc.SetInt32(kInteractiveSamplesId,4);bc.SetInt32(kInputResolutionId,0);bc.SetInt32(kIprCameraId,0);for(unsigned profile=0;profile<2;++profile)for(unsigned i=0;i<render::Count;++i){const auto f=render::Field(i);const auto& d=render::definitions[i];const Int32 id=SettingId(f,profile!=0);const Float value=f==render::Samples?(profile?1024:4096):d.initial;if(d.type==render::F)bc.SetFloat(id,value);else if(d.type==render::B)bc.SetBool(id,value!=0);else bc.SetInt32(id,Int32(value));}}
// Missing new fields use the pinned core's former effective values, never old disabled placeholders.
inline Bool ReadRenderSettings(const BaseContainer& bc,Bool ipr,Int32 frame,render::Settings& out){
 out=render::Settings();out.values[render::Samples]=Float32(ipr&&bc.GetInt32(kSettingsSchemaId,0)==0?32:bc.GetInt32(ipr?CC_PREVIEW_SAMPLES:CC_FINAL_SAMPLES,ipr?1024:256));
 if(bc.GetInt32(kSettingsSchemaId,0)>=1)for(unsigned i=0;i<render::Count;++i){const auto f=render::Field(i);const auto& d=render::definitions[i];const Int32 id=SettingId(f,ipr);const GeData* item=bc.GetDataPointer(id);if(item)out.values[i]=Float32(d.type==render::F?bc.GetFloat(id,d.initial):d.type==render::B?(bc.GetBool(id,d.initial!=0)?1:0):bc.GetInt32(id,Int32(d.initial)));}
 if(ipr){out.values[render::TimeLimit]=0;out.values[render::AutoTile]=0;}
 if(out.b(render::AnimatedSeed)){out.values[render::Seed]=Float32((UInt32(out.i(render::Seed))^UInt32(frame)*0x9e3779b9u)&0xffffffu);out.values[render::AnimatedSeed]=0;}
 return render::Valid(out);
}
inline Bool ReadDocumentRenderSettings(BaseDocument* doc,Bool ipr,render::Settings& out){auto* node=FindRenderSettings(doc);const Int32 frame=doc?doc->GetTime().GetFrame(doc->GetFps()):0;if(node)return ReadRenderSettings(node->GetDataInstanceRef(),ipr,frame,out);BaseContainer defaults;InitRenderSettings(defaults);return ReadRenderSettings(defaults,ipr,frame,out);}
Bool BuildRenderDescription(const GeListNode*,Description*,DESCFLAGS_DESC&);
Bool RegisterRenderCommands();
Bool RequestPictureViewer(BaseDocument*);
Bool RequestTeamRender(BaseDocument*);
constexpr Int32 kTeamButton=3803;
Bool StopPreviewForFinal();
Bool PreviewIsStoppedForFinal();
Bool IsFinalRenderActive();
}
