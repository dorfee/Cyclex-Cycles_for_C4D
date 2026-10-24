// SPDX-License-Identifier: GPL-3.0-or-later
// Cinecycles Cinema 4D module entry point.

#include "c4d_plugin.h"
#include "c4d_resource.h"
#include "c4d.h"
#include "plugin_ids.h"
#include "material_nodes.h"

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
}

cinema::Bool
cinema::PluginStart()
{
	return RegisterCinecyclesRenderer() && cinecycles::RegisterPreview() && cinecycles::RegisterEditorProbe() && cinecycles::RegisterTags() &&
				 cinecycles::RegisterMaterialCommands();
}

void
cinema::PluginEnd()
{
	cinecycles::ShutdownPreview();
}

cinema::Bool
cinema::PluginMessage(cinema::Int32 id, void *)
{
	// SDK requires threads/dialogs to stop before other plugins and thread services end.
	if (id == C4DPL_ENDACTIVITY || id == C4DPL_SHUTDOWNTHREADS)
	{
		cinecycles::ShutdownPreview();
		return true;
	}
	if (id == C4DPL_BUILDMENU)
		return cinecycles::BuildMenus();
	if (id == C4DPL_INIT_SYS)
		return cinema::g_resource.Init();
	return false;
}
