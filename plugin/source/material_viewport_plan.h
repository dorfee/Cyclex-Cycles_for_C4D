// SPDX-License-Identifier: GPL-3.0-or-later
// Snapshot-only viewport adapter. No document, graph, material or SDK scene pointer
// is retained by a texture job. Maxon Image API performs file decoding/conversion.
#pragma once
#include "maxon/datadictionary.h"
#include "maxon/previewimageprovider.h"
#include "maxon/urlfile_cache.h"
#include "maxon/spinlock.h"

namespace cinecycles
{
struct ViewportBakePlan
{
	maxon::DataDictionary channels;
	maxon::UInt stamp = 0;
};
struct ViewportSampleNode
{
	cinema::UInt32 type = 0;
 maxon::BaseArray<maxon::nodes::SampleFloat32> ramp;
	cinema::Vector values[18]{};
	cinema::UInt32 from[18]{};
	cinema::UInt32 outputs[18]{};
	cinema::Int image = -1;
	cinema::UInt32 interpolation = 1, extension = 0, alpha = 0;
};
struct ViewportChannelProgram
{
	maxon::Id id;
	maxon::BaseArray<ViewportSampleNode> nodes;
	cinema::Vector fallback = cinema::Vector(0);
	cinema::Vector presentedFallback = cinema::Vector(0);
	cinema::UInt32 root = 0, socket = 0, output = 0;
	cinema::Int32 operation = 0;
	cinema::Float factor = 1;
	cinema::Bool ready = true;
	cinema::Bool scalar = false;
};
struct ViewportEvaluation
{
	maxon::nodes::SampleFloat32 samples[256][7]{};
	cinema::UInt32 stamps[256][7]{};
	cinema::UInt32 generation = 0;
};
struct ViewportDecodedImage
{
	maxon::Url url;
	cinema::UInt32 colorspace = 0;
	maxon::IntVector2d size;
	maxon::nodes::SamplesFloat32Ref pixels;
	maxon::Bool loaded = false;
};
}
