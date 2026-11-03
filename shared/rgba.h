// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace cinecycles::rgba {
// Association is a data contract. Do not erase faint positive coverage with an
// arbitrary epsilon; Float32 RGBA remains unchanged until encoder conversion.
inline double InverseAlpha(float a) { return a>0 ? 1.0/double(a) : 0.0; }
inline bool ValidAlpha(float a) { return a>=0 && a<=1; }
}
