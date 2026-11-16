// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
namespace cinecycles {
// Reuse the Cyclex Object tag's icon decoder and SDK RGB24 + alpha conversion.
cinema::Bool LoadCyclexObjectIcon(cinema::BaseBitmap* target);
}
