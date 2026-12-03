// SPDX-License-Identifier: GPL-3.0-or-later
// Darwin counterpart of platform/windows/worker_location.h: CYCLEX_WORKER_DIR (development)
// -> worker/ inside the plugin folder -> module dir -> developer checkout layouts. UTF-8 paths.
#pragma once
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

namespace cinecycles::runtime
{
constexpr const char *kWorkerExecutable = "cyclex_worker";

inline bool WorkerExecutablePath(const char *folder, char *path, size_t capacity)
{
	if (!folder || !path || !capacity) return false;
	const int size = snprintf(path, capacity, "%s/%s", folder, kWorkerExecutable);
	return size > 0 && size_t(size) < capacity;
}

inline bool HasWorker(const char *folder)
{
	// Store explicit absolute paths; never resolve against Cinema's working dir.
	if (!folder || folder[0] != '/')
		return false;
	char executable[4096]{};
	struct stat info{};
	return WorkerExecutablePath(folder, executable, sizeof(executable)) && stat(executable, &info) == 0 &&
		S_ISREG(info.st_mode) && access(executable, X_OK) == 0;
}

inline bool ModuleDirectory(char *directory, size_t capacity)
{
	Dl_info info{};
	if (!dladdr(reinterpret_cast<const void *>(&ModuleDirectory), &info) || !info.dli_fname || info.dli_fname[0] != '/')
		return false;
	const size_t length = strlen(info.dli_fname);
	if (length >= capacity) return false;
	memcpy(directory, info.dli_fname, length + 1);
	char *slash = strrchr(directory, '/');
	if (!slash || slash == directory) return false;
	*slash = 0;
	return true;
}

inline bool ResolveWorkerFolder(char *directory, size_t capacity)
{
	if (!directory || capacity < 4)
		return false;
	directory[0] = 0;
	// An explicit environment override takes precedence and is never ignored silently.
	if (const char *environment = getenv("CYCLEX_WORKER_DIR"))
	{
		const size_t length = strlen(environment);
		if (!length || length >= capacity) return false;
		memcpy(directory, environment, length + 1);
		return HasWorker(directory);
	}
	char module[4096]{};
	if (!ModuleDirectory(module, sizeof(module)))
		return false;
	const char *suffixes[] = { "/worker", "" };
	for (const char *suffix : suffixes)
	{
		const int size = snprintf(directory, capacity, "%s%s", module, suffix);
		if (size > 0 && size_t(size) < capacity && HasWorker(directory))
			return true;
	}
	// Developer layout: the plugin is loaded from <repo>/build/manual-macos/<stamp>/Cyclex and
	// tools/build_worker_macos.sh installs into <repo>/build/cycles-install-macos.
	char ancestor[4096]{};
	memcpy(ancestor, module, sizeof(ancestor));
	for (int level = 0; level < 6; ++level)
	{
		const char *candidates[] = { "/cycles-install-macos", "/build/cycles-install-macos" };
		for (const char *candidate : candidates)
		{
			const int size = snprintf(directory, capacity, "%s%s", ancestor, candidate);
			if (size > 0 && size_t(size) < capacity && HasWorker(directory))
				return true;
		}
		char *slash = strrchr(ancestor, '/');
		if (!slash || slash == ancestor) break;
		*slash = 0;
	}
	// Installed plugin (plugins/Cyclex) on a machine with the standard checkout.
	if (const char *home = getenv("HOME"))
	{
		const int size = snprintf(directory, capacity, "%s/Dev/Cyclex-Cycles_for_C4D/build/cycles-install-macos", home);
		if (size > 0 && size_t(size) < capacity && HasWorker(directory))
			return true;
	}
	directory[0] = 0;
	return false;
}
}
