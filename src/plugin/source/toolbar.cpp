// SPDX-License-Identifier: GPL-3.0-or-later
// Cyclex toolbar: a dockable dialog of icon buttons for the main Cyclex commands.
// Cinema has no API to open a command palette (LoadFile refuses palette files, Load Palette...
// only shows a file dialog), so the toolbar is a plugin dialog: it docks into the layout like any
// manager, Cinema restores it with the layout, and it opens by itself once on the first start.

#include "c4d.h"
#include "c4d_plugin.h"
#include "customgui_bitmapbutton.h"
#include "plugin_ids.h"

namespace cinecycles
{
using namespace cinema;
namespace
{
// Order of the user's palette (2026-12-04); 0 = separator. Built-in commands keep Cinema's icons.
constexpr Int32 kToolbarCommands[] = {
	kCinecyclesStatusCommandId, kCyclexViewportIprCommandId, 0,
	kCyclexAddBase + Int32(AddKind::Camera), kCyclexAddBase + Int32(AddKind::Area),
	kCyclexAddBase + Int32(AddKind::Spot), kCyclexAddBase + Int32(AddKind::Sun),
	kCyclexAddBase + Int32(AddKind::SunSky), kCyclexAddBase + Int32(AddKind::Dome), 0,
	kCinecyclesObjectCommandId, kCinecyclesLightCommandId, kCinecyclesCameraCommandId, 0,
	kCinecyclesStandardMaterialCommandId, kCinecyclesConvertMaterialCommandId, kCyclexImportAssetCommandId, 0,
	13740 /* Customize Palettes */, 12672 /* Save as Startup Layout */,
};
constexpr Int32 kButtonBase = 1000;
constexpr Int32 kIconSize = 32;

class ToolbarDialog : public GeDialog
{
public:
	Bool CreateLayout() override
	{
		SetTitle("Cyclex"_s);
		GroupBegin(100, BFH_SCALEFIT | BFV_TOP, 0, 1, String(), 0);
		GroupBorderSpace(2, 2, 2, 2);
		GroupSpace(2, 0);
		Int32 index = 0;
		for (Int32 command : kToolbarCommands)
		{
			++index;
			if (command == 0)
			{
				AddSeparatorV(0, BFV_SCALEFIT);
				continue;
			}
			BaseContainer settings;
			settings.SetBool(BITMAPBUTTON_BUTTON, true);
			settings.SetInt32(BITMAPBUTTON_ICONID1, command);
			settings.SetInt32(BITMAPBUTTON_FORCE_SIZE, kIconSize);
			settings.SetString(BITMAPBUTTON_TOOLTIP, GetCommandName(command) + String("|") + GetCommandHelp(command));
			AddCustomGui(kButtonBase + index, CUSTOMGUI_BITMAPBUTTON, String(), BFH_LEFT | BFV_CENTER, 0, 0, settings);
		}
		GroupEnd();
		return true;
	}
	Bool Command(Int32 id, const BaseContainer&) override
	{
		const Int32 index = id - kButtonBase - 1;
		if (index < 0 || index >= Int32(sizeof(kToolbarCommands) / sizeof(kToolbarCommands[0])))
			return true;
		if (const Int32 command = kToolbarCommands[index])
			CallCommand(command);
		return true;
	}
};

class ToolbarCommand : public CommandData
{
public:
	Bool Execute(BaseDocument*, GeDialog*) override
	{
		return _dialog.Open(DLG_TYPE::ASYNC, kCyclexToolbarCommandId, -1, -1, 0, 0);
	}
	Bool RestoreLayout(void* secret) override
	{
		return _dialog.RestoreLayout(kCyclexToolbarCommandId, 0, secret);
	}
private:
	ToolbarDialog _dialog;
};
}

Bool RegisterToolbar();
Bool RegisterToolbar()
{
	return RegisterCommandPlugin(kCyclexToolbarCommandId, "Cyclex Toolbar"_s, 0, nullptr,
		"Dockable toolbar with the Cyclex commands"_s, NewObjClear(ToolbarCommand));
}

// Opens the toolbar once per Cinema preferences folder; afterwards the layout decides whether it is shown.
void OpenToolbarOnFirstRun();
void OpenToolbarOnFirstRun()
{
	constexpr Int32 kToolbarShown = 1;
	BaseContainer* stored = GetWorldPluginData(kCyclexToolbarCommandId);
	if (stored && stored->GetBool(kToolbarShown))
		return;
	CallCommand(kCyclexToolbarCommandId);
	BaseContainer flags;
	flags.SetBool(kToolbarShown, true);
	SetWorldPluginData(kCyclexToolbarCommandId, flags, true);
}
}
