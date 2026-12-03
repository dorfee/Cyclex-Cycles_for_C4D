// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
namespace cinecycles
{
// Wide-gamut -> linear RGB can produce negative channels for valid saturated
// colors. The light wire format and Cycles require nonnegative radiance.
inline bool LightColor(double& r, double& g, double& b)
{
	if (!std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b))
		return false;
	if (r < 0) r = 0;
	if (g < 0) g = 0;
	if (b < 0) b = 0;
	return true;
}
}
