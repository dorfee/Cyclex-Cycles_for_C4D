// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "plugin_ids.h"
namespace cinecycles {
// Creates a camera or light with its Cyclex tag as one Undo step and selects it (main thread).
// status: what was created, or why nothing was.
cinema::Bool AddCyclexObject(cinema::BaseDocument* doc, AddKind kind, cinema::String& status);
}
