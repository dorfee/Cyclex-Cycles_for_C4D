// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../../core/delta_mailbox.h"
#include "maxon/utilities/undef_win_macros.h"
#include "c4d.h"
#include "c4d_shader.h"
#include "scene_bridge.h"

namespace cinecycles
{
struct IncrementalScene;
struct IncrementalStats
{
	cinema::UInt64 checked = 0, geometry = 0, sweepMs = 0, polls = 0;
};
IncrementalScene *
CreateIncrementalScene(cinema::BaseDocument *source,
											 delta::Mailbox& mailbox,
											 cinema::Int32 width,
											 cinema::Int32 height,
											 cinema::Bool finalCamera,
											 cinema::OcioConverter *converter,
											 cinema::String& error);
void
FreeIncrementalScene(IncrementalScene *& scene);
cinema::Bool
PollIncrementalScene(IncrementalScene *scene,
										 cinema::BaseDocument *document,
										 cinema::Int32 width,
										 cinema::Int32 height,
										 cinema::Bool finalCamera,
										 cinema::String& error);
cinema::String
IncrementalCameraLabel(const IncrementalScene *scene);
IncrementalStats
GetIncrementalStats(const IncrementalScene *scene);
}

namespace cinecycles
{
cinema::Bool
CaptureIncrementalReference(IncrementalScene *, cinema::Bool, Bytes&, cinema::UInt64&, cinema::String&);
}
