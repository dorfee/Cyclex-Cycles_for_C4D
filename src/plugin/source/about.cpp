// SPDX-License-Identifier: GPL-3.0-or-later
// About Cyclex: version of the installed package (VERSION.txt, written by the Windows and macOS
// builds next to the plugin), plugin build ID, pinned Cycles revision, and links to the user guide
// (README.en.md / README.ru.md in the package) and the project page. Opened from
// Cyclex > About Cyclex... in the main menu and from the Cyclex menu of the Cyclex IPR window.

#include "c4d.h"
#include "c4d_plugin.h"
#include "plugin_ids.h"
#include "build_version.h"
#include "diagnostics_report.h"
#include "../../shared/build_identity.h"

namespace cinecycles
{
using namespace cinema;
namespace
{
constexpr Int32 kMaxVersionLines = 8;
enum : Int32 { kTextGroup = 100, kButtonGroup = 101, kTextFirst = 1000, kGuideEn = 2000, kGuideRu, kProjectPage, kDownloads, kSendDiagnostics, kClose };

Filename UserGuide(const char *language)
{
	return GeGetPluginPath() + (String("README.") + String(language) + String(".md"));
}

// Lines of VERSION.txt except the install hint. 0 for a development build loaded from a build tree.
Int32 ReadVersionLines(String *lines, Int32 capacity)
{
	const Filename file = GeGetPluginPath() + "VERSION.txt"_s;
	if (!GeFExist(file))
		return 0;
	AutoAlloc<BaseFile> f;
	if (!f || !f->Open(file, FILEOPEN::READ))
		return 0;
	Char buffer[2048]{};
	const Int64 length = f->GetLength();
	const Int64 limit = Int64(sizeof(buffer)) - 1;
	const Int count = Int(length < limit ? length : limit);
	if (count <= 0 || f->ReadBytes(buffer, count) != count)
		return 0;
	const Char install[] = "Install";
	Int32 found = 0;
	Int start = 0;
	for (Int i = 0; i <= count && found < capacity; ++i)
	{
		if (i < count && buffer[i] != '\n' && buffer[i] != '\r')
			continue;
		const Int size = i - start;
		if (size > 0)
		{
			Bool hint = size >= 7;
			for (Int k = 0; hint && k < 7; ++k)
				hint = buffer[start + k] == install[k];
			if (!hint)
			{
				Char line[512]{};
				const Int copy = size < Int(sizeof(line)) - 1 ? size : Int(sizeof(line)) - 1;
				for (Int k = 0; k < copy; ++k)
					line[k] = buffer[start + k];
				lines[found++] = String(line, STRINGENCODING::UTF8);
			}
		}
		start = i + 1;
	}
	return found;
}

// Send Diagnostics (About dialog button, Cyclex menu, Cyclex IPR window menu): only on the
// user's request, after showing what is sent.
void SendDiagnosticsNow()
{
	if (!QuestionDialog(report::Summary()))
		return;
	String lines[kMaxVersionLines];
	const Int32 count = ReadVersionLines(lines, kMaxVersionLines);
	String reportId, error;
	if (!report::Send(lines, count, reportId, error))
	{
		MessageDialog(error);
		return;
	}
	CopyToClipboard(reportId);
	MessageDialog(String("Report sent. ID: ") + reportId + String("\nThe ID is copied to the clipboard: send it to the Cyclex developer."));
}

class AboutDialog final : public GeDialog
{
public:
	Bool CreateLayout() override
	{
		SetTitle("About Cyclex"_s);
		GroupBegin(kTextGroup, BFH_SCALEFIT | BFV_SCALEFIT, 1, 0, String(), 0);
		GroupBorderSpace(12, 12, 12, 8);
		GroupSpace(0, 4);
		Int32 text = kTextFirst;
		AddStaticText(text++, BFH_SCALEFIT, 0, 0, "Cyclex - Blender Cycles renderer for Cinema 4D"_s, 0);
		String lines[kMaxVersionLines];
		const Int32 count = ReadVersionLines(lines, kMaxVersionLines);
		if (count == 0)
			AddStaticText(text++, BFH_SCALEFIT, 0, 0, "Development build (no VERSION.txt beside the plugin)"_s, 0);
		for (Int32 i = 0; i < count; ++i)
			AddStaticText(text++, BFH_SCALEFIT, 0, 0, lines[i], 0);
		AddStaticText(text++, BFH_SCALEFIT, 0, 0, String("Plugin build: " CINECYCLES_BUILD_ID), 0);
		AddStaticText(text++, BFH_SCALEFIT, 0, 0, String("Cycles: " CINECYCLES_CYCLES_SHA), 0);
		AddStaticText(text++, BFH_SCALEFIT, 0, 0, "License: GPL-3.0-or-later"_s, 0);
		GroupEnd();
		GroupBegin(kButtonGroup, BFH_SCALEFIT, 0, 1, String(), 0);
		GroupBorderSpace(12, 4, 12, 12);
		GroupSpace(6, 0);
		AddButton(kGuideEn, BFH_LEFT, 0, 0, "User Guide (English)"_s);
		AddButton(kGuideRu, BFH_LEFT, 0, 0, "User Guide (Russian)"_s);
		AddButton(kProjectPage, BFH_LEFT, 0, 0, "Project Page"_s);
		AddButton(kDownloads, BFH_LEFT, 0, 0, "Downloads"_s);
		AddButton(kSendDiagnostics, BFH_LEFT, 0, 0, "Send Diagnostics..."_s);
		AddButton(kClose, BFH_RIGHT | BFH_SCALE, 0, 0, "Close"_s);
		GroupEnd();
		return true;
	}

	Bool InitValues() override
	{
		// Guides ship in every package; a development build has none.
		Enable(kGuideEn, GeFExist(UserGuide("en")));
		Enable(kGuideRu, GeFExist(UserGuide("ru")));
		return true;
	}

	Bool Command(Int32 id, const BaseContainer& msg) override
	{
		switch (id)
		{
			case kGuideEn: (void)GeExecuteFile(UserGuide("en")); return true;
			case kGuideRu: (void)GeExecuteFile(UserGuide("ru")); return true;
			case kProjectPage: (void)GeOpenHTML("https://github.com/dorfee/Cyclex-Cycles_for_C4D"_s); return true;
			case kDownloads: (void)GeOpenHTML("https://github.com/dorfee/Cyclex-Cycles_for_C4D/releases"_s); return true;
			case kSendDiagnostics: SendDiagnosticsNow(); return true;
			case kClose: (void)Close(); return true;
			default: break;
		}
		return GeDialog::Command(id, msg);
	}
};

class AboutCommand final : public CommandData
{
public:
	Bool Execute(BaseDocument*, GeDialog*) override
	{
		AboutDialog dialog;
		return dialog.Open(DLG_TYPE::MODAL, kCyclexAboutCommandId, -1, -1, 480, 0);
	}
};

class SendDiagnosticsCommand final : public CommandData
{
public:
	Bool Execute(BaseDocument*, GeDialog*) override
	{
		SendDiagnosticsNow();
		return true;
	}
};
}

// Entry point called from main.cpp; prototype for -Wmissing-prototypes.
Bool RegisterAbout();
Bool RegisterAbout()
{
	return RegisterCommandPlugin(kCyclexAboutCommandId, "About Cyclex..."_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
					 "Installed Cyclex version, user guide and project page"_s, NewObjClear(AboutCommand)) &&
		RegisterCommandPlugin(kCyclexSendDiagnosticsCommandId, "Send Diagnostics..."_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
					 "Send an anonymous diagnostics report (hardware, versions, IPR timings) to the Cyclex developer"_s,
					 NewObjClear(SendDiagnosticsCommand));
}
}
