// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
namespace cinecycles {
// Explicit UI/capture boundaries only; never invoked by Draw or every timer poll.
void PreviewUiPhase(const char* phase, cinema::Int32 control = 0);
}
