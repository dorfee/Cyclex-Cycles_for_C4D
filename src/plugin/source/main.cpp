// SPDX-License-Identifier: GPL-3.0-or-later
// Cinecycles Cinema 4D module entry point.

#include "c4d_plugin.h"
#include "c4d_resource.h"
#include "c4d.h"
#include "plugin_ids.h"
#include "material_nodes.h"
#include "feedback.h"
#include "render_settings.h"

cinema::Bool
RegisterCinecyclesRenderer();

namespace cinecycles
{
cinema::Bool
RegisterPreview();
cinema::Bool
RegisterEditorProbe();
void
ShutdownPreview();
cinema::Bool
RegisterTags();
cinema::Bool
BuildMenus();
cinema::Bool
RegisterToolbar();
cinema::Bool
RegisterAbout();
void
OpenToolbarOnFirstRun();
}

cinema::Bool
cinema::PluginStart()
{
	if (!RegisterCinecyclesRenderer() || !cinecycles::RegisterPreview() ||
		!cinecycles::RegisterEditorProbe() || !cinecycles::RegisterTags() ||
		!cinecycles::RegisterMaterialCommands() || !cinecycles::RegisterRenderCommands() ||
		!cinecycles::RegisterToolbar())
		return false;
	// Auxiliary diagnostics must not remove the renderer and all node assets
	// when registration of its optional command/pump fails.
	if (!cinecycles::RegisterAbout())
		cinema::GePrint("Cyclex: About dialog registration failed; renderer remains available."_s);
	if (!cinecycles::RegisterFeedback())
		cinema::GePrint("Cyclex: Feedback registration failed; renderer remains available."_s);
	if (!cinecycles::RegisterViewportDiagnostics())
		cinema::GePrint("Cyclex: optional viewport diagnostics unavailable; renderer remains available."_s);
	if (!cinecycles::RegisterViewportProbe())
		cinema::GePrint("Cyclex: optional RS viewport boundary probe unavailable."_s);
	return true;
}

void
cinema::PluginEnd()
{
	cinecycles::ShutdownPreview();
	cinecycles::ShutdownMaterialBalls();
	cinecycles::ShutdownViewportDiagnostics();
	cinecycles::FeedbackShutdown();
}

cinema::Bool
cinema::PluginMessage(cinema::Int32 id, void *)
{
	if (id == C4DPL_PROGRAM_STARTED)
	{
		cinecycles::OpenToolbarOnFirstRun();
		return true;
	}
	// SDK requires threads/dialogs to stop before other plugins and thread services end.
	if (id == C4DPL_ENDACTIVITY || id == C4DPL_SHUTDOWNTHREADS)
	{
		cinecycles::ShutdownPreview();
		cinecycles::ShutdownMaterialBalls();
		cinecycles::ShutdownViewportDiagnostics();
		cinecycles::FeedbackShutdown();
		return true;
	}
	if (id == C4DPL_BUILDMENU)
		return cinecycles::BuildMenus();
	if (id == C4DPL_INIT_SYS)
		return cinema::g_resource.Init();
	return false;
}
