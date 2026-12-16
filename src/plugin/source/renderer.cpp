/************************************************************************
 * LuxC4D - CINEMA 4D plug-in for export to LuxRender                   *
 * (http://www.luxrender.net)                                           *
 *                                                                      *
 * Author:                                                              *
 * Marcus Spranger (abstrax)                                            *
 *                                                                      *
 ************************************************************************
 *                                                                      *
 * This file is part of LuxC4D.                                         *
 *                                                                      *
 * LuxC4D is free software: you can redistribute it and/or modify       *
 * it under the terms of the GNU General Public License as published by *
 * the Free Software Foundation, either version 3 of the License, or    *
 * (at your option) any later version.                                  *
 *                                                                      *
 * LuxC4D is distributed in the hope that it will be useful,            *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of       *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the        *
 * GNU General Public License for more details.                         *
 *                                                                      *
 * You should have received a copy of the GNU General Public License    *
 * along with LuxC4D.  If not, see <http://www.gnu.org/licenses/>.      *
 ************************************************************************/

// Adaptation: Cinecycles, SDK 2026.3; see licenses/PROVENANCE.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "c4d.h"
#include "c4d_videopostdata.h"
#include "c4d_tools.h"
#include "maxon/job.h"
#include "lib_activeobjectmanager.h"
#include "drendersettings.h"
#include "zmultipass.h"
#include "plugin_ids.h"
#include "scene_bridge.h"
#include "render_settings.h"
#include "material_nodes.h"
#include "render_commands.inc"
#include "team_render_server.inc"
#include "../res/description/vpcyclex.h"
#include "../res/description/cc_future_ids.h"
#include "extra_layout.h"
#include "../../core/platform/win32_compat.h" // POSIX only; empty on Windows.
#if defined(__APPLE__)
#include <stdio.h> // renamex_np
#endif

namespace
{
class CinecyclesRenderer final : public cinema::VideoPostData
{
	INSTANCEOF(CinecyclesRenderer, cinema::VideoPostData)

public:
    cinecycles::TeamFrame* _teamFrame=nullptr;
    // Native Cinema AOV sub-IDs allocated for this render; NOTOK = not requested.
    cinema::Int32 _aovLayers[cinecycles::aov::kCount];
    void Free(cinema::GeListNode* node) override {cinecycles::EndTeamFrame(_teamFrame);SUPER::Free(node);}
    cinema::Bool NetFrameInit(cinema::BaseVideoPost* node,cinema::BaseDocument* doc,cinema::RenderJob* job,cinema::Int32,const cinema::NetRenderData* data,cinema::MultipassBitmap* bitmap,cinema::BaseThread* thread,cinema::Int32& depth) override{return cinecycles::BeginTeamFrame(_teamFrame,node,doc,job,data,bitmap,thread,depth);}
    void NetFrameFree(cinema::BaseVideoPost*) override{cinecycles::EndTeamFrame(_teamFrame);}
    cinema::Bool NetFrameMessage(cinema::BaseVideoPost*,const cinema::C4DUuid& remote,const cinema::NetRenderBuffer& data,cinema::NetRenderBuffer* result) override{return cinecycles::TeamFrameMessage(_teamFrame,remote,data,result);}
    cinema::Bool NetCreateBuffer(cinema::BaseVideoPost*,cinema::VideoPostStruct*,cinema::Int32,cinema::Int32,cinema::Int32,cinema::Int32,cinema::Int32& id,cinema::Int32& subid) override{id=VPBUFFER_RGBA;subid=NOTOK;return true;}
	static cinema::NodeData *Alloc()
	{
		return NewObjClear(CinecyclesRenderer);
	}

	// Adapted from LuxC4DSettings::Init and GetDDescription (see PROVENANCE).
	// Detached nodes have no document; defaults must not read render settings.
	cinema::Bool Init(cinema::GeListNode *node, cinema::Bool isCloneInit) override
	{
		if (!node)
			return false;
		if (isCloneInit)
			return true;
		cinema::BaseContainer& data = static_cast<cinema::BaseVideoPost *>(node)->GetDataInstanceRef();
		cinecycles::InitRenderSettings(data);
		return true;
	}

    cinema::Bool Read(cinema::GeListNode* node,cinema::HyperFile* hf,cinema::Int32 level) override
    {
      if(!node||!hf||!SUPER::Read(node,hf,level))return false;
      if(level>=1){cinema::Int32 version=0;return hf->ReadInt32(&version)&&version==1;}
      auto& bc=static_cast<cinema::BaseVideoPost*>(node)->GetDataInstanceRef();
      for(unsigned profile=0;profile<2;++profile)for(unsigned f=1;f<cinecycles::render::Count;++f)bc.RemoveData(cinecycles::SettingId(cinecycles::render::Field(f),profile!=0));
      bc.SetInt32(cinecycles::kSettingsSchemaId,0);bc.SetInt32(CC_PREVIEW_SAMPLES,32);bc.SetInt32(CC_PREVIEW_SCALE,100);
      return true;
    }
    cinema::Bool Write(const cinema::GeListNode* node,cinema::HyperFile* hf) const override
    {return hf&&SUPER::Write(node,hf)&&hf->WriteInt32(1);}
    cinema::Bool CopyTo(cinema::NodeData* destination,const cinema::GeListNode* source,cinema::GeListNode* target,cinema::COPYFLAGS flags,cinema::AliasTrans* trans) const override
    {return SUPER::CopyTo(destination,source,target,flags,trans);}
	cinema::Bool GetDDescription(const cinema::GeListNode *node,
															 cinema::Description *description,
															 cinema::DESCFLAGS_DESC& flags) const override
	{
		return cinecycles::BuildRenderDescription(node,description,flags);
	}

	cinema::Bool GetDEnabling(const cinema::GeListNode *node,
														const cinema::DescID& id,
														const cinema::GeData& value,
														cinema::DESCFLAGS_ENABLE flags,
														const cinema::BaseContainer *description) const override
	{
		if (!node)
			return false;
		const cinema::Int32 parameter = id[0].id;
        if(parameter==cinecycles::kUnsupportedText || (parameter>=cinecycles::kUnsupportedRows && parameter<cinecycles::kUnsupportedRows+10) || (parameter>=cinecycles::presentation::StageRows && parameter<cinecycles::presentation::StageRows+cinecycles::presentation::kStageCount) ||parameter==cinecycles::kOptixUnavailableId)return false;
        const auto& bc=static_cast<const cinema::BaseVideoPost*>(node)->GetDataInstanceRef();
        if(parameter==cinecycles::presentation::ExposureEnabled || parameter==cinecycles::presentation::GammaEnabled || parameter==cinecycles::presentation::SaturationEnabled)return bc.GetBool(cinecycles::presentation::CorrectionsEnabled,true);
        if(parameter==cinecycles::presentation::Exposure)return bc.GetBool(cinecycles::presentation::CorrectionsEnabled,true)&&bc.GetBool(cinecycles::presentation::ExposureEnabled,true);
        if(parameter==cinecycles::presentation::Gamma)return bc.GetBool(cinecycles::presentation::CorrectionsEnabled,true)&&bc.GetBool(cinecycles::presentation::GammaEnabled,true);
        if(parameter==cinecycles::presentation::Saturation)return bc.GetBool(cinecycles::presentation::CorrectionsEnabled,true)&&bc.GetBool(cinecycles::presentation::SaturationEnabled,true);
        if(cinecycles::save_here::IsParameter(parameter))return cinecycles::save_here::Enabling(bc,parameter);
        if(parameter==cinecycles::presentation::ConfigSource)return bc.GetBool(cinecycles::presentation::DisplayEnabled,true);
        if(parameter==cinecycles::presentation::ViewPrecision)return bc.GetBool(cinecycles::presentation::DisplayEnabled,true);
        if(parameter==cinecycles::presentation::ConfigFile)return false; // Keep the full path stored; display its basename below.
        if(parameter==cinecycles::presentation::ConfigFileName||parameter==cinecycles::presentation::ConfigBrowse)return bc.GetBool(cinecycles::presentation::DisplayEnabled,true)&&cinecycles::presentation::SourceOf(bc)==3;
        if(parameter==cinecycles::presentation::DocumentSettings)return cinecycles::presentation::SourceOf(bc)==0;
        const auto* doc=node->GetDocument();
        const cinema::Bool ocio=cinecycles::presentation::Read(&bc).config.IsPopulated() ||
          (doc && doc->GetDataInstanceRef().GetInt32(cinema::DOCUMENT_COLOR_MANAGEMENT)==cinema::DOCUMENT_COLOR_MANAGEMENT_OCIO);
        if(parameter==cinecycles::presentation::ToneEnabled || parameter==cinecycles::presentation::DisplayName)return bc.GetBool(cinecycles::presentation::DisplayEnabled,true)&&ocio;
        if(parameter==cinecycles::presentation::ViewName)return bc.GetBool(cinecycles::presentation::DisplayEnabled,true)&&bc.GetBool(cinecycles::presentation::ToneEnabled,true)&&ocio;
        for(unsigned profile=0;profile<2;++profile)for(unsigned f=0;f<cinecycles::render::Count;++f)
          if(parameter==cinecycles::SettingId(cinecycles::render::Field(f),profile!=0)){
            cinecycles::render::Settings settings;cinecycles::ReadRenderSettings(bc,profile!=0,0,settings,false);
            if(profile!=0 && bc.GetBool(cinecycles::kIprUseFinalId,false))return false; // IPR previews Final values
            if(f==cinecycles::render::Noise||f==cinecycles::render::MinSamples)return settings.b(cinecycles::render::Adaptive);
            if(f==cinecycles::render::SubsetOffset||f==cinecycles::render::SubsetLength)return settings.b(cinecycles::render::Subset);
            if(f==cinecycles::render::LightThreshold)return !settings.b(cinecycles::render::LightTree);
            if(f==cinecycles::render::TimeLimit||f==cinecycles::render::AutoTile)return profile==0;
            if(f==cinecycles::render::TileSize)return profile==0&&settings.b(cinecycles::render::AutoTile);
#if defined(__APPLE__)
            if(f==cinecycles::render::Denoise)return true; // OpenImageDenoise runs with CPU and Metal
#else
            if(f==cinecycles::render::Denoise)return cinecycles::backend::Local(unsigned(bc.GetInt32(CC_DEVICE,cinema::Int32(cinecycles::backend::kDefault))))==cinecycles::backend::kGpu||settings.b(cinecycles::render::Denoise);
#endif
            if(f==cinecycles::render::DenoiseStart||f==cinecycles::render::DenoiseInputs)return settings.b(cinecycles::render::Denoise);
            return true;
          }
        return SUPER::GetDEnabling(node,id,value,flags,description);
	}


    void GetColorProfileInfo(cinema::BaseVideoPost* node,cinema::VideoPostStruct* vps,cinema::ColorProfileInfo& info) override
    {
      // Native PV owns the display transform. Supply profiles, never pre-bake its view.
      if(!node || !cinecycles::presentation::HasSettings(node->GetDataInstanceRef()))return;
      auto* doc=vps && vps->doc?vps->doc:node->GetDocument();if(!doc)return;
      iferr(auto view=cinecycles::presentation::Make(doc,cinecycles::presentation::Read(node->GetDataInstance())))
      {
        cinecycles::FeedbackDeferred(cinecycles::FeedbackLevel::Error,"render.color_profile"_s,cinema::String(err.ToString()));return;
      }
      else
      {
        // The buffer's own space (Save Here > Cinema Save > Buffer Space, see WriteFrame).
        maxon::ColorProfile rendering=maxon::ColorSpaces::RGBspace().GetDefaultLinearColorProfile();
        if(node->GetDataInstanceRef().GetInt32(cinecycles::save_here::BufferSpace,cinecycles::save_here::BufferDocument)==cinecycles::save_here::BufferDocument &&
           doc->GetDataInstanceRef().GetInt32(cinema::DOCUMENT_COLOR_MANAGEMENT)==cinema::DOCUMENT_COLOR_MANAGEMENT_OCIO) {
          maxon::ColorProfile render,display,viewProfile,thumbnail;doc->GetOcioProfiles(render,display,viewProfile,thumbnail);
          if(render)rendering=render;
        }
        if(info.renderingColorSpace)info.renderingColorSpace->SetInternalProfile(rendering);
        if(info.viewColorSpace)info.viewColorSpace->SetInternalProfile(view->viewProfile);
        if(info.displayColorSpace)info.displayColorSpace->SetInternalProfile(view->displayProfile);
      }
    }
    cinema::Bool Message(cinema::GeListNode* node,cinema::Int32 type,void* data) override
    {
      if(type==MSG_GETALLASSETS&&node&&data)return cinecycles::CollectRenderAssets(node->GetDocument(),static_cast<cinema::AssetData*>(data));
      if(type==MSG_DESCRIPTION_COMMAND && node && data){const auto* command=static_cast<cinema::DescriptionCommand*>(data);const cinema::Int32 id=command->_descId[0].id;
        if(id==cinecycles::kRenderPvButton)return cinecycles::RequestPictureViewer(node->GetDocument());
        if(id==cinecycles::save_here::AovRefreshLayers) {
          auto* post=static_cast<cinema::BaseVideoPost*>(node);auto* doc=post->GetDocument();if(!doc)return true;
          if(!doc->StartUndo())return false;
          const cinema::Bool synced=cinecycles::save_here::SyncMultiPass(post);doc->EndUndo();
          if(!synced)cinecycles::FeedbackDeferred(cinecycles::FeedbackLevel::Error,"render.aov_sync"_s,"Cannot allocate native Light Group / Puzzle Matte entries."_s);
          return true;
        }
        if(id==cinecycles::kAdvancedButton){cinema::CallCommand(kCinecyclesAdvancedCommandId);return true;}
        if(id==cinecycles::kTeamButton)return cinecycles::RequestTeamRender(node->GetDocument());
        if(id==cinecycles::presentation::DocumentSettings) {
          // Project Settings in the Attribute Manager. Never switch the manager from inside its own
          // description command (re-entrant layout crashed Cinema), and never SetObject a hooked mode:
          // after this message, only switch the mode; the Project mode hook supplies the document.
          iferr(auto job=maxon::JobRef::Create([]()->maxon::Result<void>{
            cinema::ActiveObjectManager_SetMode(cinema::ACTIVEOBJECTMODE::DOCUMENT,true);return maxon::OK;})){}
          else job.Enqueue(maxon::JobQueueRef::GetMainThreadQueue());
          return true;
        }
        if(id==cinecycles::presentation::ConfigBrowse) {
          auto* post=static_cast<cinema::BaseVideoPost*>(node);auto* doc=post->GetDocument();if(!doc)return true;
          cinema::Filename file=post->GetDataInstanceRef().GetFilename(cinecycles::presentation::ConfigFile);
          if(!file.FileSelect(cinema::FILESELECTTYPE::ANYTHING,cinema::FILESELECT::LOAD,"Select OCIO config"_s))return true;
          if(post->GetDocument()!=doc||cinema::GetActiveDocument()!=doc)return true;
          if(!doc->StartUndo())return false;
          if(!doc->AddUndo(cinema::UNDOTYPE::CHANGE,post)){doc->EndUndo();return false;}
          post->GetDataInstanceRef().SetFilename(cinecycles::presentation::ConfigFile,file);
          post->SetDirty(cinema::DIRTYFLAGS::DATA);doc->EndUndo();cinema::EventAdd();return true;
        }
      }
      if(type==MSG_DESCRIPTION_POSTSETPARAMETER && node) {
        static_cast<cinema::BaseVideoPost*>(node)->GetDataInstanceRef().SetInt32(cinecycles::kSettingsSchemaId,1);
        // Native parameter editing already owns the Undo block for this synchronization.
        if(const auto* post=static_cast<const cinema::DescriptionPostSetValue*>(data);post&&post->descid) {
          const cinema::Int32 changed=(*post->descid)[0].id;
          // Save Here colour: Preset applies its values; editing a filled field makes it Custom.
          if(changed==cinecycles::save_here::Preset||cinecycles::save_here::IsPresetField(changed))
            cinecycles::save_here::AfterEdit(static_cast<cinema::BaseVideoPost*>(node)->GetDataInstanceRef(),changed);
          // A display/view name belongs to one config (a view also to one display): a new config
          // clears both, a new display clears the view, as the Cyclex IPR window does.
          {
            auto& data=static_cast<cinema::BaseVideoPost*>(node)->GetDataInstanceRef();
            if(changed==cinecycles::presentation::ConfigSource||changed==cinecycles::presentation::ConfigFile){
              data.SetString(cinecycles::presentation::DisplayName,cinema::String());data.SetString(cinecycles::presentation::ViewName,cinema::String());
            }
            else if(changed==cinecycles::presentation::DisplayName)data.SetString(cinecycles::presentation::ViewName,cinema::String());
          }
          // OCIO dropdowns list names of the current config/display: rebuild them after such a change.
          if(changed==cinecycles::save_here::Preset||changed==cinecycles::save_here::FileConfig||changed==cinecycles::save_here::FileConfigPath||
             changed==cinecycles::save_here::FileDisplay||changed==cinecycles::presentation::DisplayName||changed==cinecycles::presentation::ConfigSource||
             changed==cinecycles::presentation::ConfigFile||changed==cinecycles::presentation::DisplayEnabled)
            static_cast<cinema::BaseVideoPost*>(node)->SetDirty(cinema::DIRTYFLAGS::DESCRIPTION);
          const cinema::Int32 pass=cinecycles::save_here::PassOf(changed);
          const cinema::Int32 matte=cinecycles::save_here::MatteOf(changed);
          if(changed==cinecycles::save_here::AovMode||changed==cinecycles::save_here::AovLightGroups||changed==cinecycles::save_here::AovLightRemainder||(matte>=0&&changed==cinecycles::save_here::MatteId(cinema::UInt(matte),0))||(pass>=0&&(changed==cinecycles::save_here::PassNameId(cinema::UInt(pass))||changed==cinecycles::save_here::PassEnabledId(cinema::UInt(pass)))))
            if(!cinecycles::save_here::SyncMultiPass(static_cast<cinema::BaseVideoPost*>(node)))
              cinecycles::FeedbackDeferred(cinecycles::FeedbackLevel::Error,"render.aov_sync"_s,"Cannot allocate native AOV entries. Change the AOV setting again to retry."_s);
        }
      }
      return SUPER::Message(node,type,data);
    }
    cinema::Bool SetDParameter(cinema::GeListNode* node,const cinema::DescID& id,const cinema::GeData& value,cinema::DESCFLAGS_SET& flags) override
    {
      auto* p=static_cast<cinema::BaseVideoPost*>(node);
      if(p && value.GetType()==cinema::DA_LONG){
        namespace pr=cinecycles::presentation;namespace sh=cinecycles::save_here;
        const cinema::Int32 row=id[0].id,entry=value.GetInt32();
        auto& b=p->GetDataInstanceRef();cinema::BaseDocument* doc=p->GetDocument();
        if(row==pr::DisplayName||row==pr::ViewName){
          // Dropdown entry -> OCIO name (0 = the config's default). "Missing" keeps the stored name.
          if(entry!=sh::kMissingName){
            cinema::String name;
            if(entry>=sh::kNameBase){
              const auto names=pr::Names(doc,pr::Read(&b));const auto& list=row==pr::DisplayName?names.displays:names.views;
              if(entry-sh::kNameBase<list.GetCount())name=list[entry-sh::kNameBase];
            }
            b.SetString(row,name);
            if(row==pr::DisplayName&&b.GetString(pr::ViewName).IsPopulated()){
              // Views belong to a display: a view the new display lacks falls back to its default.
              const auto names=pr::Names(doc,pr::Read(&b));
              if(pr::IndexOf(names.views,b.GetString(pr::ViewName))==NOTOK)b.SetString(pr::ViewName,cinema::String());
            }
          }
          flags|=cinema::DESCFLAGS_SET::PARAM_SET;return true;
        }
        if(sh::IsNameChoice(row)){sh::SetNameChoice(b,doc,row,entry);flags|=cinema::DESCFLAGS_SET::PARAM_SET;return true;}
      }
      return SUPER::SetDParameter(node,id,value,flags);
    }
    cinema::Bool GetDParameter(const cinema::GeListNode* node,const cinema::DescID& id,cinema::GeData& value,cinema::DESCFLAGS_GET& flags) const override
    {
      const auto* p=static_cast<const cinema::BaseVideoPost*>(node);
      if(p && id[0].id==cinecycles::presentation::ConfigFileName){
        const cinema::Filename file=p->GetDataInstanceRef().GetFilename(cinecycles::presentation::ConfigFile);
        value=cinema::GeData(file.IsPopulated()?file.GetFileString():cinema::String("No file selected"));
        flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;
      }
      if(p && id[0].id>=cinecycles::presentation::StageRows && id[0].id<cinecycles::presentation::StageRows+cinecycles::presentation::kStageCount){
        value.SetString(cinecycles::presentation::StageText(cinecycles::presentation::Read(p->GetDataInstance()),id[0].id-cinecycles::presentation::StageRows));
        flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;
      }
      if(p && cinecycles::save_here::IsParameter(id[0].id)){
        if(id[0].id==cinecycles::save_here::AovSummary){const auto* doc=p->GetDocument();const auto* rd=doc?const_cast<cinema::BaseDocument*>(doc)->GetActiveRenderData():nullptr;
          value=cinema::GeData(cinecycles::save_here::AovChain(p->GetDataInstanceRef(),rd&&rd->GetDataInstanceRef().GetBool(RDATA_MULTIPASS_ENABLE)));flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;}
        {
          namespace sh=cinecycles::save_here;
          const cinema::Int32 row=id[0].id;
          auto* doc=const_cast<cinema::BaseDocument*>(p->GetDocument());
          const auto& b=p->GetDataInstanceRef();
          if(row==sh::Writes||row==sh::VsIpr||row==sh::FileTag||row==sh::CinemaWrites||row==sh::VsSaveHere){
            value=cinema::GeData(row==sh::Writes?sh::WritesText(b,doc):row==sh::VsIpr?sh::VsIprText(b):row==sh::FileTag?sh::FileTagText(b,doc):
              row==sh::CinemaWrites?sh::CinemaWritesText(b,doc):sh::VsSaveHereText(b,doc));
            flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;
          }
        }
        if(cinecycles::save_here::IsNameChoice(id[0].id)&&
           cinecycles::save_here::GetNameChoice(p->GetDataInstanceRef(),const_cast<cinema::BaseDocument*>(p->GetDocument()),id[0].id,value)){flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;}
        if(cinecycles::save_here::Default(p->GetDataInstanceRef(),id[0].id,value)){flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;}
      }
      if(p && (id[0].id==cinecycles::presentation::DisplayName||id[0].id==cinecycles::presentation::ViewName)){
        // Stored as the OCIO name; shown as its dropdown entry (see save_here::kNameBase).
        const auto& b=p->GetDataInstanceRef();const cinema::String name=b.GetString(id[0].id);
        cinema::Int32 entry=0;
        if(name.IsPopulated()){
          const auto names=cinecycles::presentation::Names(const_cast<cinema::BaseDocument*>(p->GetDocument()),cinecycles::presentation::Read(&b));
          const cinema::Int32 index=cinecycles::presentation::IndexOf(id[0].id==cinecycles::presentation::DisplayName?names.displays:names.views,name);
          entry=index==NOTOK?cinecycles::save_here::kMissingName:cinecycles::save_here::kNameBase+index;
        }
        value=cinema::GeData(entry);flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;
      }
      if(p && id[0].id==cinecycles::presentation::ConfigSource && !p->GetDataInstanceRef().GetDataPointer(id[0].id)){
        value=cinema::GeData(cinecycles::presentation::SourceOf(p->GetDataInstanceRef()));flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;
      }
      if(p && !p->GetDataInstanceRef().GetDataPointer(id[0].id) && ((id[0].id>=cinecycles::presentation::DisplayEnabled && id[0].id<=cinecycles::presentation::CorrectionsEnabled) ||
        (id[0].id>=cinecycles::presentation::ExposureEnabled && id[0].id<=cinecycles::presentation::SaturationEnabled))) {
        const auto parameter=id[0].id;
        value=parameter==cinecycles::presentation::DisplayEnabled||parameter==cinecycles::presentation::ToneEnabled||parameter==cinecycles::presentation::CorrectionsEnabled||
          (parameter>=cinecycles::presentation::ExposureEnabled&&parameter<=cinecycles::presentation::SaturationEnabled)?cinema::GeData(true):
          parameter==cinecycles::presentation::ConfigFile?cinema::GeData(cinema::Filename()):
          parameter==cinecycles::presentation::DisplayName||parameter==cinecycles::presentation::ViewName?cinema::GeData(cinema::String()):
          cinema::GeData(cinema::Float(parameter==cinecycles::presentation::Exposure?0:1));
        flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;
      }
      if(p && !p->GetDataInstanceRef().GetDataPointer(id[0].id))
        for(unsigned profile=0;profile<2;++profile)for(unsigned f=0;f<cinecycles::render::Count;++f)
          if(id[0].id==cinecycles::SettingId(cinecycles::render::Field(f),profile!=0)){
            cinecycles::render::Settings settings;cinecycles::ReadRenderSettings(p->GetDataInstanceRef(),profile!=0,0,settings,false);
            const auto kind=cinecycles::render::definitions[f].type;
            if(kind==cinecycles::render::F)value.SetFloat(settings.values[f]);else if(kind==cinecycles::render::B)value.SetInt32(cinema::Int32(settings.values[f]!=0));else value.SetInt32(cinema::Int32(settings.values[f]));
            flags|=cinema::DESCFLAGS_GET::PARAM_GET;return true;
          }
      return SUPER::GetDParameter(node,id,value,flags);
    }

	cinema::Bool RenderEngineCheck(const cinema::BaseVideoPost *, cinema::Int32 id) const override
	{
		// Official SDK renderer callback: only render-settings tabs, not foreign commands.
		switch (id)
		{
			case RENDERSETTING_STATICTAB_ANTIALIASING:
			case RENDERSETTING_STATICTAB_OPTIONS:
			case RENDERSETTING_STATICTAB_OVERRIDEMAT:
				return false;
			default:
				return true;
		}
	}

    cinema::VIDEOPOSTINFO GetRenderInfo(cinema::BaseVideoPost*) override{return cinema::VIDEOPOSTINFO::NETFRAME;}
    void AllocateBuffers(cinema::BaseVideoPost* node,cinema::Render* render,cinema::BaseDocument* doc) override
    {
      for(auto& id:_aovLayers)id=NOTOK;
      if(!render)return;
      render->AllocateBuffer(VPBUFFER_ALPHA,0,32,false);
      // Native AOV buffers enter Cinema Save/Multi-Pass directly, without a Post Effects pass.
      // Use the effective render settings (takes/queue), never the active document RenderData.
      if(!node||!render->GetRenderData().GetBool(RDATA_MULTIPASS_ENABLE))return;
      const cinema::UInt64 mask=cinecycles::save_here::MultiPassMask(node->GetDataInstanceRef());
      // Light Group / Puzzle Matte layers (same layout the final bridge resolves from this document).
      cinecycles::save_here::ExtraLayout extraLayout;
      iferr(cinecycles::save_here::BuildExtra(node->GetDataInstanceRef(),doc,extraLayout))extraLayout.buffers.Reset();
      // The render snapshot can predate UI synchronization (loaded scenes, queue, takes).
      // Configure native naming on the effective render, without modifying the document.
      if(mask||extraLayout.buffers.GetCount()) {
        cinema::BaseContainer output=render->GetRenderData();
        output.SetBool(RDATA_MULTIPASS_SUFFIX,true);
        output.SetBool(RDATA_MULTIPASS_USERNAMES,true);
        render->SetRenderData(output);
      }
      for(cinema::UInt i=0;i<cinecycles::aov::kCount;++i)if(mask&(cinema::UInt64(1)<<i)) {
        const cinema::Int32 subid=cinecycles::save_here::BufferId(i);
        if(render->AllocateBuffer(VPBUFFER_AOV,subid,32,true))_aovLayers[i]=subid;
      }
      for(const cinema::Int32 subid:extraLayout.buffers)render->AllocateBuffer(VPBUFFER_AOV,subid,32,true);
    }
	cinema::RENDERRESULT Execute(cinema::BaseVideoPost *node, cinema::VideoPostStruct *vps) override
	{
		if (!vps)
			return cinema::RENDERRESULT::FAILED;

		// Adapt Maxon's custom-renderer sequence (Manuel, PluginCafe topic 11774):
		// skip Cinema's rasterizer at RENDER/open, then render at INNER/open.
		// SkipRenderProcess is a per-render SDK call, not a document setting.
		if (!vps->open || (vps->vp != cinema::VIDEOPOSTCALL::RENDER && vps->vp != cinema::VIDEOPOSTCALL::INNER))
			return cinema::RENDERRESULT::OK;
		if (vps->error && *vps->error != cinema::RENDERRESULT::OK)
			return *vps->error;
		if (vps->thread && vps->thread->TestBreak())
			return cinema::RENDERRESULT::USERBREAK;

		if (vps->vp == cinema::VIDEOPOSTCALL::RENDER)
		{
			if (!vps->vd)
				return cinema::RENDERRESULT::FAILED;
			vps->vd->SkipRenderProcess();
			return cinema::RENDERRESULT::OK;
		}

		// SDK objects remain local to this synchronous render callback.
		const cinema::RENDERRESULT result = cinecycles::IsTeamSingleFrame(vps)?cinecycles::RenderTeamWithWorker(node,vps,_teamFrame):cinecycles::RenderWithWorker(node,vps,_aovLayers);
		if (vps->error && result != cinema::RENDERRESULT::OK)
			*vps->error = result;
		return result;
	}
};
}

#include "save_here.inc"

cinema::Bool RegisterCinecyclesRenderer(); // Called from main.cpp.
cinema::Bool
RegisterCinecyclesRenderer()
{
	return cinema::RegisterVideoPostPlugin(kCinecyclesRendererId,
																				 "Cyclex"_s,
																				 PLUGINFLAG_VIDEOPOST_ISRENDERER | PLUGINFLAG_VIDEOPOST_ISRENDERER_NET,
																				 CinecyclesRenderer::Alloc,
																				 "vpcyclex"_s,
																				 1,
																				 0);
}
