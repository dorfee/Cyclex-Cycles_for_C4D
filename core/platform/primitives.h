// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// SDK-free process-local primitives. No platform handle is serialized on the wire.
// Windows keeps the original Heap/Interlocked/SRW/Event operations. POSIX uses
// native C/POSIX equivalents so this boundary does not add STL to the C4D plugin.
#include <stddef.h>
#include <stdint.h>
#if defined(_WIN32)
#include "windows/primitives.h"
#elif defined(__APPLE__) || defined(__linux__)
#include "posix/primitives.h"
#else
#error Unsupported Cyclex platform primitives
#endif
