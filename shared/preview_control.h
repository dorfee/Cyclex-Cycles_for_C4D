// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"
// Named capability: the 32-bit feature mask is occupied; retired bits stay retired.
// Public Cycles pause policy, not a scene delta or proof of CUDA queue drainage.
namespace cinecycles::preview_control
{
constexpr unsigned kRequest = 21, kApplied = 22, kBytes = 24;
constexpr delta::U64 kMaxSequence = 0x7fffffffffffffffull;
inline bool HasCapability(const char *p, unsigned n)
{
 const char token[] = "PreviewControl=1";
 if (!p) return false;
 for (unsigned i = 0; i + sizeof(token) - 1 <= n; ++i)
  if ((!i || p[i-1] == ' ') && !memcmp(p+i, token, sizeof(token)-1) &&
      (i+sizeof(token)-1 == n || p[i+sizeof(token)-1] == ' ')) return true;
 return false;
}
// epoch U64, sequence U64, paused U32, reserved U32. Sequence is connection-wide.
inline bool Valid(const unsigned char *p, unsigned n)
{
 return p && n == kBytes && delta::R64(p) && delta::R64(p+8) &&
  delta::R64(p+8) <= kMaxSequence && delta::R32(p+16) <= 1 && !delta::R32(p+20);
}
inline void Encode(unsigned char *p, delta::U64 epoch, delta::U64 sequence, bool paused)
{
 delta::W64(p, epoch); delta::W64(p+8, sequence);
 delta::W32(p+16, paused ? 1u : 0u); delta::W32(p+20, 0);
}
}
