// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Independent worker identity: never inferred from plugin/package labels.
#define CINECYCLES_WORKER_BUILD_ID "2026.10.31.worker-render-settings-net"
#define CINECYCLES_CYCLES_SHA "a456b761034dda42c32eef9f4aae0fa5a5c9f604"
namespace cinecycles::identity {
constexpr unsigned kFeature=1u<<24, kMessage=18, kMaxBytes=2048;
}
