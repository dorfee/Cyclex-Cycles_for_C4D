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
#include "plugin_ids.h"
#include "scene_bridge.h"
#include "../res/description/vpcinecycles.h"
#include "../res/description/cc_future_ids.h"

namespace
{
class CinecyclesRenderer final : public cinema::VideoPostData
{
	INSTANCEOF(CinecyclesRenderer, cinema::VideoPostData)

public:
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
		data.SetInt32(CC_FINAL_SAMPLES, 256);
		data.SetInt32(CC_PREVIEW_SAMPLES, 64);
		data.SetInt32(CC_PREVIEW_SCALE, 50);
		data.SetInt32(CC_MAX_BOUNCES, 12);
		data.SetInt32(CC_DEVICE, 1);
		return true;
	}

	cinema::Bool GetDDescription(const cinema::GeListNode *node,
															 cinema::Description *description,
															 cinema::DESCFLAGS_DESC& flags) const override
	{
		if (!node || !description || !description->LoadDescription(node->GetType()))
			return false;
		flags |= cinema::DESCFLAGS_DESC::LOADED;
		return SUPER::GetDDescription(node, description, flags);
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
		// These old prototype fields were never read by the renderer/Preview.
		if (IsCinecyclesPlaceholder(parameter) || parameter == CC_MAX_BOUNCES ||
				parameter == CC_PREVIEW_SAMPLES || parameter == CC_PREVIEW_SCALE)
			return false;
		return SUPER::GetDEnabling(node, id, value, flags, description);
	}

	cinema::Bool RenderEngineCheck(const cinema::BaseVideoPost *, cinema::Int32 id) const override
	{
		// Official SDK renderer callback: only render-settings tabs, not foreign commands.
		switch (id)
		{
			case RENDERSETTING_STATICTAB_MULTIPASS:
			case RENDERSETTING_STATICTAB_ANTIALIASING:
			case RENDERSETTING_STATICTAB_OPTIONS:
			case RENDERSETTING_STATICTAB_STEREO:
			case RENDERSETTING_STATICTAB_NET:
			case RENDERSETTING_STATICTAB_OVERRIDEMAT:
				return false;
			default:
				return true;
		}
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
		const cinema::RENDERRESULT result = cinecycles::RenderWithWorker(node, vps);
		if (vps->error && result != cinema::RENDERRESULT::OK)
			*vps->error = result;
		return result;
	}
};
}

cinema::Bool
RegisterCinecyclesRenderer()
{
	return cinema::RegisterVideoPostPlugin(kCinecyclesRendererId,
																				 "Cinecycles (Prototype)"_s,
																				 PLUGINFLAG_VIDEOPOST_ISRENDERER,
																				 CinecyclesRenderer::Alloc,
																				 "vpcinecycles"_s,
																				 0,
																				 0);
}
