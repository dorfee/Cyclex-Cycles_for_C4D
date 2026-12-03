// SPDX-License-Identifier: GPL-3.0-or-later
// Shared path selection for IPR and offline rendering. No C4D objects are read
// from render threads; the only persistent setting belongs to this plugin.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wchar.h>
#include <stdio.h>

namespace cinecycles::runtime
{
inline bool HasWorker(const wchar_t *folder)
{
	if (!folder || !folder[0])
		return false;
	// Store explicit absolute paths; never resolve against Cinema's working dir.
	if (!(folder[0] && folder[1] == L':' && (folder[2] == L'\\' || folder[2] == L'/')) &&
			!(folder[0] == L'\\' && folder[1] == L'\\'))
		return false;
	wchar_t executable[16384]{};
	if (swprintf_s(executable, L"%s\\cyclex_worker.exe", folder) < 0)
		return false;
	const DWORD attributes = GetFileAttributesW(executable);
	return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

// Full path of the worker executable inside a folder found by ResolveWorkerFolder.
inline bool WorkerExecutablePath(const wchar_t *folder, wchar_t *path, size_t capacity)
{
	return folder && path && capacity && swprintf_s(path, capacity, L"%s\\cyclex_worker.exe", folder) >= 0;
}

inline bool ModuleDirectory(wchar_t *directory, DWORD capacity)
{
	HMODULE module = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			 reinterpret_cast<LPCWSTR>(&ModuleDirectory), &module))
		return false;
	const DWORD count = GetModuleFileNameW(module, directory, capacity);
	if (!count || count >= capacity)
		return false;
	wchar_t *slash = wcsrchr(directory, L'\\');
	if (!slash)
		return false;
	*slash = 0;
	return true;
}

// The worker ships inside the plugin folder (<plugins>/Cyclex/worker), wherever that folder
// is installed: Program Files, AppData or a custom plugin path. No per-machine setting.
inline bool ResolveWorkerFolder(wchar_t *directory, DWORD capacity)
{
	if (!directory || capacity < 4)
		return false;
	directory[0] = 0;
	// Development override only; never ignored silently when it points to a missing worker.
	const DWORD environment = GetEnvironmentVariableW(L"CYCLEX_WORKER_DIR", directory, capacity);
	if (environment)
		return environment < capacity && HasWorker(directory);
	wchar_t module[16000]{};
	if (!ModuleDirectory(module, 16000))
		return false;
	const wchar_t *suffixes[] = { L"\\worker", L"" };
	for (const auto *suffix : suffixes)
	{
		if (swprintf_s(directory, capacity, L"%s%s", module, suffix) >= 0 && HasWorker(directory))
			return true;
	}
	directory[0] = 0;
	return false;
}
}
