// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
namespace cinecycles {
enum class PreviewRoute { Legacy, RenderViewTest };
// UI/main-thread routing only. Each backend retains its own scene/mailbox/frame.
cinema::Bool OtherPreviewActive(PreviewRoute);
// Explicit UI/capture boundaries only; never invoked by Draw or every timer poll.
void PreviewUiPhase(PreviewRoute, const char* phase, cinema::Int32 control = 0);
void TraceRenderViewTestViewport(cinema::BaseDocument*,cinema::BaseDraw*,cinema::Int32,cinema::Bool);
}
