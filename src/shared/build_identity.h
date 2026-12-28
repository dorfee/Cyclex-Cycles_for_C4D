// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Independent worker identity: never inferred from plugin/package labels.
#define CINECYCLES_WORKER_BUILD_ID "local-worker-20261201-235806-207"
#define CINECYCLES_CYCLES_SHA "b3f6262640f1a2f2d10b55b6ffccbf310ce0f981"
namespace cinecycles::identity {
constexpr unsigned kFeature=1u<<24, kMessage=18, kMaxBytes=2048;
}
