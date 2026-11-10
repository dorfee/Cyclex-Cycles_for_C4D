// SPDX-License-Identifier: GPL-3.0-or-later
// Darwin counterpart of platform/windows/worker_location.h: same resolution order
// (CINECYCLES_WORKER_DIR -> cinecycles.ini [Cinecycles] WorkerDirectory beside the
// plugin module -> package layouts worker/, cycles-install/, module dir). UTF-8 paths.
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
constexpr const char *kWorkerExecutable = "cinecycles_worker";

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

inline bool ConfigurationPath(char *path, size_t capacity)
{
	char directory[4096]{};
	if (!ModuleDirectory(directory, sizeof(directory))) return false;
	const int size = snprintf(path, capacity, "%s/cinecycles.ini", directory);
	return size > 0 && size_t(size) < capacity;
}

// Minimal INI reader for the single key the Windows profile API also writes.
inline bool ReadConfiguredFolder(const char *config, char *directory, size_t capacity)
{
	FILE *file = fopen(config, "rb");
	if (!file) return false;
	char line[8192];
	bool section = false, found = false;
	while (!found && fgets(line, sizeof(line), file))
	{
		size_t length = strlen(line);
		while (length && (line[length - 1] == '\n' || line[length - 1] == '\r')) line[--length] = 0;
		if (line[0] == '[') {section = strcmp(line, "[Cinecycles]") == 0;continue;}
		if (section && strncmp(line, "WorkerDirectory=", 16) == 0)
		{
			const size_t value = strlen(line + 16);
			if (value && value < capacity) {memcpy(directory, line + 16, value + 1);found = true;}
			else break;
		}
	}
	fclose(file);
	return found;
}

inline bool ResolveWorkerFolder(char *directory, size_t capacity)
{
	if (!directory || capacity < 4)
		return false;
	directory[0] = 0;
	// An explicit environment override takes precedence and is never ignored silently.
	if (const char *environment = getenv("CINECYCLES_WORKER_DIR"))
	{
		const size_t length = strlen(environment);
		if (!length || length >= capacity) return false;
		memcpy(directory, environment, length + 1);
		return HasWorker(directory);
	}
	char config[4096]{};
	// A stale INI entry (moved/deleted worker) falls through to the defaults below.
	if (ConfigurationPath(config, sizeof(config)) && ReadConfiguredFolder(config, directory, capacity) && HasWorker(directory))
		return true;
	char module[4096]{};
	if (!ModuleDirectory(module, sizeof(module)))
		return false;
	const char *suffixes[] = { "/worker", "/cycles-install", "" };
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

// Rewrites only [Cinecycles] WorkerDirectory; other sections/keys are preserved.
// Temporary file + rename keeps the previous file intact on failure.
inline bool RememberWorkerFolder(const char *directory)
{
	if (!HasWorker(directory))
		return false;
	for (const char *p = directory; *p; ++p)
		if (*p == '\r' || *p == '\n')
			return false;
	char config[4096]{}, temporary[4200]{};
	if (!ConfigurationPath(config, sizeof(config)) ||
			snprintf(temporary, sizeof(temporary), "%s.tmp-%d", config, int(getpid())) <= 0)
		return false;
	FILE *output = fopen(temporary, "wb");
	if (!output) return false;
	bool ok = true, section = false, written = false, sawSection = false;
	if (FILE *input = fopen(config, "rb"))
	{
		char line[8192];
		while (ok && fgets(line, sizeof(line), input))
		{
			size_t length = strlen(line);
			while (length && (line[length - 1] == '\n' || line[length - 1] == '\r')) line[--length] = 0;
			if (line[0] == '[')
			{
				if (section && !written) {ok = fprintf(output, "WorkerDirectory=%s\n", directory) > 0;written = true;}
				section = strcmp(line, "[Cinecycles]") == 0;
				sawSection = sawSection || section;
			}
			else if (section && strncmp(line, "WorkerDirectory=", 16) == 0)
			{
				if (!written) ok = fprintf(output, "WorkerDirectory=%s\n", directory) > 0;
				written = true;
				continue;
			}
			ok = ok && fprintf(output, "%s\n", line) >= 0;
		}
		fclose(input);
	}
	else if (errno != ENOENT)
		ok = false;
	if (ok && !written)
		ok = (sawSection && section ? fprintf(output, "WorkerDirectory=%s\n", directory)
			: fprintf(output, "[Cinecycles]\nWorkerDirectory=%s\n", directory)) > 0;
	ok = fclose(output) == 0 && ok;
	if (!ok || rename(temporary, config) != 0)
	{
		unlink(temporary);
		return false;
	}
	return true;
}
}
