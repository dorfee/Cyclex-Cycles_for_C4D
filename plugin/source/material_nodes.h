// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "c4d_basematerial.h"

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
	MaterialValues uniform;
	maxon::BaseArray<cinema::UChar> structure;
	maxon::BaseArray<MaterialImage> images;
};
struct MaterialImagePath
{
	cinema::String source, document, resolved;
	cinema::Bool relative = false;
};
// Main-thread adapter. Paths and parameters only; image pixels stay in Cycles.
maxon::Result<cinema::Bool> ReadCinecyclesGraph(cinema::BaseMaterial *material,
	cinema::BaseDocument *doc, MaterialGraphData& result, cinema::String& error,
	maxon::BaseArray<MaterialImagePath> *paths = nullptr);
cinema::Bool
RegisterMaterialCommands();
}
