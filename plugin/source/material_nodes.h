// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "c4d_basematerial.h"
#include "maxon/urlfile_cache.h"
#include "maxon/job.h"
#include "maxon/jobqueue.h"
#include "maxon/iostreams.h"
#include <atomic>

namespace cinecycles
{
struct MaterialValues
{
	cinema::Vector color = cinema::Vector(0.8), emission = cinema::Vector(0);
	cinema::Bool principled = false;
	cinema::Float emissionStrength = 1;
	cinema::Float roughness = 0.5, metallic = 0, ior = 1.5, specular = 0.5, transmission = 0, alpha = 1;
};
maxon::Result<cinema::Bool>
ReadCinecyclesMaterial(cinema::BaseMaterial *material, MaterialValues& values, cinema::String& error,
	cinema::Bool graphDefaults = false);
struct MaterialImage
{
	cinema::UInt32 id = 0, colorspace = 0, interpolation = 1, extension = 0, alpha = 0, valueNode = 0;
	cinema::String filename;
};
struct MaterialGraphData
{
	// Set only by explicit allowlist/input rejection, never by an SDK failure.
	cinema::Bool inputRejected = false, pendingImages = false;
	MaterialValues uniform;
	maxon::BaseArray<cinema::UChar> structure;
	maxon::BaseArray<MaterialImage> images;
};
// Result fields are immutable after ready.store(release); capture reads only
// after acquire. StrongRef keeps the SDK file-cache entry alive for the IPR epoch.
struct MaterialImageResolution
{
	maxon::Url source;
	maxon::UrlFileCacheEntry cache;
	maxon::String path;
	maxon::Error failure;
	std::atomic<bool> ready{false};
};
struct MaterialImagePath
{
	cinema::String source, document, resolved;
	cinema::Bool relative = false;
	cinema::UInt64 attemptMs = 0;
	maxon::StrongRef<MaterialImageResolution> asset;
};
// Main-thread adapter. Paths and parameters only; image pixels stay in Cycles.
maxon::Result<cinema::Bool> ReadCinecyclesGraph(cinema::BaseMaterial *material,
	cinema::BaseDocument *doc, MaterialGraphData& result, cinema::String& error,
	maxon::BaseArray<MaterialImagePath> *paths = nullptr);
cinema::Bool
RegisterMaterialCommands();
}
