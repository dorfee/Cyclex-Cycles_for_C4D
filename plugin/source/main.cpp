// SPDX-License-Identifier: GPL-3.0-or-later
// Cinecycles Cinema 4D module entry point.

#include "c4d_plugin.h"
#include "c4d_resource.h"
#include "c4d.h"
#include "plugin_ids.h"

cinema::Bool RegisterCinecyclesRenderer();

namespace
{
class CinecyclesStatusCommand final : public cinema::CommandData
{
public:
	cinema::Bool Execute(cinema::BaseDocument*, cinema::GeDialog*) override
	{
		cinema::GePrint("Cinecycles: VideoPost prototype registered; Cycles worker is not implemented. Rendering is unavailable."_s);
		return true;
	}
};

cinema::Bool RegisterCinecyclesStatusCommand()
{
	return cinema::RegisterCommandPlugin(
		kCinecyclesStatusCommandId, "Cinecycles Status"_s, 0, nullptr,
		"Print Cinecycles prototype status to the Console"_s,
		NewObjClear(CinecyclesStatusCommand));
}
}

cinema::Bool cinema::PluginStart()
{
	return RegisterCinecyclesRenderer() && RegisterCinecyclesStatusCommand();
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
