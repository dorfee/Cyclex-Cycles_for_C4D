// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#if defined(_WIN32)
#include "platform/windows/worker_location.h"
#elif defined(__APPLE__)
#include "platform/darwin/worker_location.h"
#else
#error Cyclex worker location is implemented for Windows and macOS only
#endif