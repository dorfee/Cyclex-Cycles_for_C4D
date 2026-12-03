// SPDX-License-Identifier: GPL-3.0-or-later
// Included by material_nodes.cpp before InitNodeSpace.
//
// Cinema compiles registered description databases into
// <prefs>/description.db/<database id>[.<language>].<version>_<hash>.bin and
// revalidates that cache by file time only. A Cyclex folder copied with older
// file times (any package built before Cinema last started) is then served from
// the stale cache: ports added since then are missing on every node, and every
// material that reads them falls back to the magenta placeholder
// ("Missing Cyclex material port"). Our own entries are purged once per plugin
// build, before the database is registered; Cinema rebuilds them from res/nodes.
#include <string>
static void PurgeStaleDescriptionCache()
{
#if defined(_WIN32)
	iferr_scope_handler { return; }; // Best effort: never block node space startup.
	const char *build = CINECYCLES_BUILD_ID;
	const DWORD buildLength = DWORD(strlen(build));
	const maxon::Url prefs = maxon::Application::GetUrl(maxon::APPLICATION_URLTYPE::PREFS_DIR) iferr_return;
	// PREFS_DIR is the per-version user folder; also accept its parent in case a
	// configuration points it at the inner prefs directory.
	for (const maxon::Url& root : { prefs, prefs.GetDirectory() })
	{
		maxon::Url cache = root;
		cache.Append("description.db"_s) iferr_return; // Append modifies in place.
		const String directory = cache.GetSystemPath() iferr_return;
		maxon::Utf16CharBuffer wide;
		directory.GetUtf16(wide) iferr_return;
		std::wstring base(reinterpret_cast<const wchar_t *>(wide.GetFirst()), size_t(wide.GetCount()));
		const DWORD attributes = GetFileAttributesW(base.c_str());
		if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
			continue;
		base += L"\\";
		const std::wstring marker = base + L"org.cinecycles.build-id";
		char stored[256] {};
		DWORD read = 0;
		HANDLE file = CreateFileW(marker.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file != INVALID_HANDLE_VALUE)
		{
			if (!ReadFile(file, stored, DWORD(sizeof(stored) - 1), &read, nullptr)) read = 0;
			CloseHandle(file);
		}
		if (read == buildLength && memcmp(stored, build, read) == 0)
			return; // Cache was already rebuilt for this plugin build.
		Bool clean = true;
		Int removed = 0;
		WIN32_FIND_DATAW item;
		HANDLE find = FindFirstFileW((base + L"org.cinecycles.nodes.module.db*.bin").c_str(), &item);
		if (find != INVALID_HANDLE_VALUE)
		{
			do
			{
				if (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
				if (DeleteFileW((base + item.cFileName).c_str())) ++removed;
				else clean = false;
			} while (FindNextFileW(find, &item));
			FindClose(find);
		}
		if (!clean)
		{
			// Keep the old marker so the next start retries the purge.
			ApplicationOutput("Cyclex: could not remove the cached node descriptions in @. Close Cinema 4D and delete org.cinecycles.nodes.module.db*.bin there.", directory);
			return;
		}
		if (removed)
			ApplicationOutput("Cyclex: removed @ cached node description file(s) of an older Cyclex build.", removed);
		file = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file != INVALID_HANDLE_VALUE)
		{
			DWORD written = 0;
			WriteFile(file, build, buildLength, &written, nullptr);
			CloseHandle(file);
		}
		return;
	}
#endif
}
