// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../c4d_symbols.h"
// Field IDs are disabled independently of group IDs, so planned groups still expand.
inline bool IsCinecyclesPlaceholder(int id) { return id >= 30000 && id <= 32999; }
