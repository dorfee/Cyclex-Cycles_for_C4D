// SPDX-License-Identifier: GPL-3.0-or-later
// Render device values (CC_DEVICE / Start payload +20), ROADMAP B2 step 5:
// CPU=0, OptiX=1, Metal=2. Saved CPU/OptiX values keep their meaning. Metal is not a
// feature-mask bit (the 32-bit mask is full); a worker announces it in BuildInfo as
// "BackendMetal=1", and OpenImageDenoise as "DenoiseOIDN=1". The platform's GPU entry
// is OptiX on Windows and Metal on macOS, as in Blender.
#pragma once
namespace cinecycles::backend {
inline constexpr unsigned kCpu = 0, kOptix = 1, kMetal = 2;
#if defined(__APPLE__)
inline constexpr unsigned kGpu = kMetal;
inline constexpr const char kGpuName[] = "Metal";
#else
inline constexpr unsigned kGpu = kOptix;
inline constexpr const char kGpuName[] = "OptiX";
#endif
inline constexpr unsigned kDefault = kGpu;
// A scene saved on the other platform stores that platform's GPU (Metal on macOS, OptiX on
// Windows): GPU means this platform's GPU, CPU stays CPU, unknown values fall back to the default.
inline constexpr unsigned Local(unsigned device) {return device == kCpu ? kCpu : (device == kOptix || device == kMetal) ? kGpu : kDefault;}
inline constexpr const char kMetalToken[] = "BackendMetal=1";
inline constexpr const char kOidnToken[] = "DenoiseOIDN=1";
template <unsigned N>
inline bool HasToken(const char *p, unsigned n, const char (&token)[N])
{
	if (!p) return false;
	for (unsigned i = 0; i + N - 1 <= n; ++i)
	{
		unsigned k = 0;
		while (k < N - 1 && p[i + k] == token[k]) ++k;
		if (k == N - 1) return true;
	}
	return false;
}
} // namespace cinecycles::backend
