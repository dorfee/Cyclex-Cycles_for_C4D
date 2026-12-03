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
	cinema::Vector coatColor=cinema::Vector(1),sheenColor=cinema::Vector(1);
	cinema::Float coat=0,coatRoughness=.03,coatIor=1.5,sheen=0,sheenRoughness=.5;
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
struct MaterialParameter
{
 cinema::UInt32 node = 0, socket = 0, type = 0;
 maxon::BaseArray<cinema::UChar> bytes;
};
struct MaterialSurface
{
 cinema::UInt32 id = 0;
 MaterialValues values;
};
struct MaterialImageIssue
{
 cinema::String source, path, detail;
};
struct MaterialGraphData
{
	// Set only by explicit allowlist/input rejection, never by an SDK failure.
	cinema::Bool inputRejected = false, pendingImages = false;
	// An Image Texture plays a sequence: the capture depends on the document frame.
	cinema::Bool timeDependent = false;
	MaterialValues uniform;
	maxon::BaseArray<MaterialSurface> surfaces;
	maxon::BaseArray<cinema::UChar> structure;
	maxon::BaseArray<MaterialImage> images;
 maxon::BaseArray<MaterialImageIssue> imageIssues;
	maxon::BaseArray<MaterialParameter> parameters;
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
	// Main-thread polling bookkeeping; async results stay immutable after ready.
	cinema::Bool completionObserved = false;
	cinema::UInt64 attemptMs = 0;
	maxon::StrongRef<MaterialImageResolution> asset;
};
maxon::Result<cinema::Bool> ResolveLightResource(const cinema::String&,cinema::BaseDocument*,maxon::BaseArray<MaterialImagePath>&,cinema::String&,cinema::Bool&);
// Main-thread adapter. Paths and parameters only; image pixels stay in Cycles.
// Safe main-thread data observer only; no graph evaluation or shader capture.
maxon::Result<cinema::Bool> ReadCinecyclesGraphStamp(cinema::BaseMaterial *material, cinema::UInt64& stamp);
maxon::Result<cinema::Bool> ReadCinecyclesGraph(cinema::BaseMaterial *material,
	cinema::BaseDocument *doc, MaterialGraphData& result, cinema::String& error,
	maxon::BaseArray<MaterialImagePath> *paths = nullptr);
maxon::Result<cinema::Bool> ReadForeignMaterialGraph(cinema::BaseMaterial*,cinema::BaseDocument*,MaterialGraphData&,cinema::String&,maxon::BaseArray<MaterialImagePath>*,cinema::UInt64,cinema::UInt64,cinema::Bool);
cinema::String DescribeMaterialSource(cinema::BaseMaterial *material);
cinema::Bool CollectRenderAssets(cinema::BaseDocument*,cinema::AssetData*);
cinema::Bool
RegisterMaterialCommands();
cinema::Bool RegisterViewportDiagnostics();
cinema::Bool RegisterViewportProbe();
void ShutdownViewportDiagnostics();
void ShutdownMaterialBalls(); // cancels queued/running shader ball renders
}
