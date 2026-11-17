// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Renderer-independent values. Native C4D render/layer visibility is a separate
// gate, not part of inherited Cinecycles group overrides.
namespace cinecycles::object_settings
{
constexpr unsigned kVersion = 2;
enum Group : unsigned { Visibility = 1, Matte = 2, Geometry = 4, ObjectId = 8, Exclusion = 16, LightGroup = 32, Motion = 64 };
enum Ray : unsigned { Camera = 1, Diffuse = 2, Glossy = 4, Transmission = 8, Volume = 16, Shadow = 32, All = 63 };
struct State
{
	unsigned rays = All, passId = 0;
	unsigned lightGroup = 0; // extra::NameHash of the Light Group name, 0 = none
	bool motionTransform = true, motionDeform = true; // Final motion blur opt-out (Render Settings > Motion Blur)
	bool holdout = false, excluded = false;
	float terminatorGeometry = 0.1f, terminatorShading = 0; // Pinned Cycles defaults.
};
struct Override
{
	bool enabled = true;
	unsigned groups = 0;
	State values;
};
inline Override Legacy(bool enabled, bool excluded)
{
	Override o;
	o.enabled = enabled;
	o.groups = excluded ? Exclusion : 0;
	o.values.excluded = excluded;
	return o; // Legacy false never cleared an ancestor's Exclude.
}
// Call nearest first. Each group is atomic: a child replaces the complete group
// from its parent, not an AND/OR of independent visibility booleans.
inline void Accumulate(State& state, unsigned& resolved, const Override& local)
{
	if (!local.enabled) return;
	const unsigned take = local.groups & ~resolved;
	if (take & Visibility) state.rays = local.values.rays;
	if (take & Matte) state.holdout = local.values.holdout;
	if (take & Geometry)
	{
		state.terminatorGeometry = local.values.terminatorGeometry;
		state.terminatorShading = local.values.terminatorShading;
	}
	if (take & ObjectId) state.passId = local.values.passId;
	if (take & LightGroup) state.lightGroup = local.values.lightGroup;
	if (take & Motion) { state.motionTransform = local.values.motionTransform; state.motionDeform = local.values.motionDeform; }
	if (take & Exclusion) state.excluded = local.values.excluded;
	resolved |= take;
}
}
