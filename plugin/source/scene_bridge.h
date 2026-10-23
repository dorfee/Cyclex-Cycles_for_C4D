// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "c4d_videopostdata.h"
#include "maxon/basearray.h"

namespace cinecycles
{
using Bytes = maxon::BaseArray<cinema::UChar>;
struct ExportOptions
{
	cinema::Bool clay = false;
};
cinema::Bool
ExportSnapshot(cinema::BaseDocument *document,
							 cinema::BaseThread *thread,
							 cinema::Int32 width,
							 cinema::Int32 height,
							 Bytes& output,
							 cinema::String& error,
							 const ExportOptions& options = ExportOptions{});
cinema::RENDERRESULT
RenderWithWorker(cinema::BaseVideoPost *node, cinema::VideoPostStruct *vps);
}
