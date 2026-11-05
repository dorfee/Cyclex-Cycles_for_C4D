// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "worker_client_types.h"
#if defined(_WIN32)
#include "platform/windows/worker_client.h"
#else
// Never return an empty successful frame or silently launch a different renderer.
#error Cyclex Darwin worker transport is not implemented yet (B2.2)
#endif