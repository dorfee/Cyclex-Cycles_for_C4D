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
	if (swprintf_s(executable, L"%s\\cinecycles_worker.exe", folder) < 0)
		return false;
	const DWORD attributes = GetFileAttributesW(executable);
	return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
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

inline bool ConfigurationPath(wchar_t *path, DWORD capacity)
{
	wchar_t directory[16000]{};
	return ModuleDirectory(directory, 16000) &&
		swprintf_s(path, capacity, L"%s\\cinecycles.ini", directory) >= 0;
}

inline bool ResolveWorkerFolder(wchar_t *directory, DWORD capacity)
{
	if (!directory || capacity < 4)
		return false;
	directory[0] = 0;
	// An explicit environment override takes precedence and is never ignored
	// silently when it points to a missing worker.
	const DWORD environment = GetEnvironmentVariableW(L"CINECYCLES_WORKER_DIR", directory, capacity);
	if (environment)
		return environment < capacity && HasWorker(directory);
	wchar_t config[16384]{};
	if (ConfigurationPath(config, 16384))
	{
		const DWORD count = GetPrivateProfileStringW(L"Cinecycles", L"WorkerDirectory", L"", directory, capacity, config);
		if (count)
			return count < capacity - 1 && HasWorker(directory);
	}
	// Portable package layouts; no machine-specific development path is baked in.
	wchar_t module[16000]{};
	if (!ModuleDirectory(module, 16000))
		return false;
	const wchar_t *suffixes[] = { L"\\worker", L"\\cycles-install", L"" };
	for (const auto *suffix : suffixes)
	{
		if (swprintf_s(directory, capacity, L"%s%s", module, suffix) >= 0 && HasWorker(directory))
			return true;
	}
	directory[0] = 0;
	return false;
}

inline bool RememberWorkerFolder(const wchar_t *directory)
{
	if (!HasWorker(directory))
		return false;
	for (const wchar_t *p = directory; *p; ++p)
		if (*p == L'\r' || *p == L'\n')
			return false;
	wchar_t config[16384]{};
	if (!ConfigurationPath(config, 16384))
		return false;
	// Windows profile APIs preserve Unicode paths when the file has a UTF-16 BOM.
	HANDLE file = CreateFileW(config, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file != INVALID_HANDLE_VALUE)
	{
		const unsigned char bom[] = { 0xff, 0xfe };
		DWORD written = 0;
		const bool ok = WriteFile(file, bom, sizeof(bom), &written, nullptr) && written == sizeof(bom);
		CloseHandle(file);
		if (!ok)
			return false;
	}
	else if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS)
		return false;
	return WritePrivateProfileStringW(L"Cinecycles", L"WorkerDirectory", directory, config) != FALSE;
}
}
