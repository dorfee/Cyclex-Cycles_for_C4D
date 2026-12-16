// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Send Diagnostics (About Cyclex): anonymous report to cyclex.tech, sent only on user request.
#include "c4d.h"

namespace cinecycles::report
{
// Text for the confirmation dialog: what the report contains.
cinema::String Summary();
// Builds and sends the report (main thread, blocking). On success reportId = "CX-…".
cinema::Bool Send(const cinema::String* versionLines, cinema::Int32 versionCount, cinema::String& reportId,
	cinema::String& error);
}
