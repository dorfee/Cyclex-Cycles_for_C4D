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


// Modified for Cinecycles: native submenu and test-scene commands, SDK 2026.3.
// SPDX-License-Identifier: GPL-3.0-or-later
// Cinecycles Cinema 4D module entry point.
// Registration adapted from LuxC4D (Marcus Spranger); see PROVENANCE.md.
#include "c4d_plugin.h"
#include "c4d_resource.h"
#include "c4d.h"
#include "plugin_ids.h"

cinema::Bool RegisterCinecyclesRenderer();

namespace
{
constexpr cinema::Int32 kUseRenderer = 1000;
constexpr cinema::Int32 kOpenSettings = 1001;
constexpr cinema::Int32 kCreateTestScene = 1002;
constexpr cinema::Int32 kRenderCpu = 1003;
constexpr cinema::Int32 kShowStatus = 1004;
constexpr cinema::Int32 kUiEventId = 1987654323;

// Main-thread requests only. No document/SDK pointers survive the command call.
cinema::Bool g_createScenePending = false;
cinema::Bool g_openSettingsPending = false;

cinema::Bool UseRenderer(cinema::BaseDocument* doc, cinema::Bool recordUndo)
{
	if (!doc)
		return false;
	cinema::RenderData* renderData = doc->GetActiveRenderData();
	if (!renderData)
		return false;
	cinema::BaseVideoPost* existing = renderData->GetFirstVideoPost();
	while (existing && existing->GetType() != kCinecyclesRendererId)
		existing = existing->GetNext();
	if (existing && renderData->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE) == kCinecyclesRendererId)
		return true;
	cinema::BaseVideoPost* created = nullptr;
	if (!existing)
	{
		created = cinema::BaseVideoPost::Alloc(kCinecyclesRendererId);
		if (!created)
			return false;
	}
	if (recordUndo)
	{
		doc->StartUndo();
		doc->AddUndo(cinema::UNDOTYPE::CHANGE, renderData);
	}
	if (created)
	{
		renderData->InsertVideoPost(created);
		if (recordUndo)
			doc->AddUndo(cinema::UNDOTYPE::NEWOBJ, created);
	}
	renderData->GetDataInstanceRef().SetInt32(RDATA_RENDERENGINE, kCinecyclesRendererId);
	if (recordUndo)
		doc->EndUndo();
	if (recordUndo)
		cinema::EventAdd();
	return true;
}

cinema::Bool CreateTestScene()
{
	// Called by our MessageData after the command/MCP dispatch has returned.
	// InsertBaseDocument can destroy an empty active document (SDK contract).
	cinema::BaseDocument* scene = cinema::BaseDocument::Alloc();
	if (!scene)
		return false;
	cinema::BaseObject* cube = cinema::BaseObject::Alloc(Ocube);
	if (!cube)
	{
		cinema::BaseDocument::Free(scene);
		return false;
	}
	scene->InsertObject(cube, nullptr, nullptr);
	cube->SetName("Cinecycles Cube"_s);
	cube->SetAbsPos(cinema::Vector(0.0, 100.0, 0.0));
	cinema::BaseObject* floor = cinema::BaseObject::Alloc(Oplane);
	if (!floor)
	{
		cinema::BaseDocument::Free(scene);
		return false;
	}
	scene->InsertObject(floor, nullptr, nullptr);
	floor->SetName("Cinecycles Ground"_s);
	floor->GetDataInstanceRef().SetFloat(PRIM_PLANE_WIDTH, 800.0);
	floor->GetDataInstanceRef().SetFloat(PRIM_PLANE_HEIGHT, 800.0);
	cinema::BaseObject* light = cinema::BaseObject::Alloc(Olight);
	if (!light)
	{
		cinema::BaseDocument::Free(scene);
		return false;
	}
	scene->InsertObject(light, nullptr, nullptr);
	light->SetName("Cinecycles Test Light"_s);
	light->SetAbsPos(cinema::Vector(300.0, 400.0, -300.0));
	if (!UseRenderer(scene, false))
	{
		cinema::BaseDocument::Free(scene);
		return false;
	}
	scene->SetDocumentName("Cinecycles Test"_s);
	scene->SetActiveObject(cube, SELECTION_NEW);
	cinema::InsertBaseDocument(scene);
	cinema::EventAdd();
	return true;
}

class CinecyclesUiEvents final : public cinema::MessageData
{
public:
	cinema::Bool CoreMessage(cinema::Int32 id, const cinema::BaseContainer&) override
	{
		if (id != kUiEventId)
			return true;
		const cinema::Bool createScene = g_createScenePending;
		const cinema::Bool openSettings = g_openSettingsPending;
		g_createScenePending = false;
		g_openSettingsPending = false;
		if (createScene && !CreateTestScene())
			cinema::GePrint("Cinecycles: could not create the test scene."_s);
		if (openSettings)
			cinema::CallCommand(12161);
		return true;
	}
};

class CinecyclesMenuCommand final : public cinema::CommandData
{
public:
	cinema::Bool Execute(cinema::BaseDocument*, cinema::GeDialog*) override
	{
		cinema::StatusSetText("Cinecycles prototype: settings ready; Cycles worker unavailable."_s);
		cinema::GePrint("Cinecycles: native menu/settings loaded. Cycles worker and rendering are not implemented."_s);
		return true;
	}

	cinema::Bool ExecuteSubID(cinema::BaseDocument* doc, cinema::Int32 subid,
		cinema::GeDialog* parentManager) override
	{
		switch (subid)
		{
			case kUseRenderer:
				return UseRenderer(doc, true);
			case kOpenSettings:
				if (!UseRenderer(doc, true))
					return false;
				g_openSettingsPending = true;
				cinema::SpecialEventAdd(kUiEventId);
				return true;
			case kCreateTestScene:
				g_createScenePending = true;
				cinema::SpecialEventAdd(kUiEventId);
				return true;
			case kShowStatus:
				return Execute(doc, parentManager);
			default:
				// Disabled actions must also refuse direct/hotkey invocation.
				return false;
		}
	}

	cinema::Bool GetSubContainer(cinema::BaseDocument* doc, cinema::BaseContainer& submenu,
		cinema::GeDialog*) override
	{
		// Public SDK CommandData submenu container, no foreign command hooks.
		cinema::BaseContainer entries;
		entries.SetString(1, "Cinecycles"_s);
		const cinema::RenderData* renderData = doc ? doc->GetActiveRenderData() : nullptr;
		const cinema::Bool selected = renderData &&
			renderData->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE) == kCinecyclesRendererId;
		entries.SetString(kUseRenderer, !doc ? "Use Cinecycles&d&"_s :
			selected ? "Use Cinecycles&c&"_s : "Use Cinecycles"_s);
		entries.SetString(kOpenSettings, doc ? "Render settings..."_s : "Render settings...&d&"_s);
		entries.SetString(kCreateTestScene, "Create test scene"_s);
		entries.SetString(kRenderCpu, "Render CPU (worker unavailable)&d&"_s);
		entries.SetString(kShowStatus, "Status"_s);
		submenu.InsData(0, entries);
		return true;
	}
};

cinema::Bool RegisterCinecyclesMenu()
{
	return cinema::RegisterCommandPlugin(
		kCinecyclesStatusCommandId, "Cinecycles"_s, 0, nullptr,
		"Cinecycles renderer, settings and test scene"_s,
		NewObjClear(CinecyclesMenuCommand));
}
}

cinema::Bool cinema::PluginStart()
{
	return RegisterCinecyclesRenderer() && RegisterCinecyclesMenu() &&
		cinema::RegisterMessagePlugin(kUiEventId, "Cinecycles UI events"_s, 0,
			NewObjClear(CinecyclesUiEvents));
}

void cinema::PluginEnd()
{
}

cinema::Bool cinema::PluginMessage(cinema::Int32 id, void*)
{
	if (id == C4DPL_INIT_SYS)
		return cinema::g_resource.Init();
	return false;
}


