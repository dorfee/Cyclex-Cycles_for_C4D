// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "plugin_ids.h"
#include "../res/description/cc_tag_ids.h"
#include "../res/description/tccobject.h"
#include "../../shared/object_settings.h"
#include "../../shared/extra_passes.h"

namespace cinecycles
{
// Light Group name -> wire key (extra::NameHash of the UTF-8 bytes; 0 = no group).
inline unsigned LightGroupHash(const cinema::String& name)
{
	if (!name.IsPopulated()) return 0;
	char text[1024]{};
	const cinema::Int32 size = name.GetCString(text, sizeof(text) - 1, cinema::STRINGENCODING::UTF8);
	return size > 0 ? extra::NameHash(reinterpret_cast<const unsigned char*>(text), unsigned(size)) : 0;
}
// Nearest overriding Light Group name of an object (or its hierarchy), empty = none.
inline cinema::String ResolveLightGroupName(cinema::BaseObject *object)
{
	for (; object; object = object->GetUp() ? object->GetUp() : object->GetCacheParent())
		if (auto *tag = object->GetTag(kCinecyclesObjectTagId))
		{
			const auto& d = tag->GetDataInstanceRef();
			if (d.GetInt32(CC_OBJECT_TAG_VERSION) >= int(object_settings::kVersion) && d.GetBool(CC_TAG_ENABLED, true) &&
					d.GetBool(CC_OBJECT_OVERRIDE_LIGHTGROUP))
				return d.GetString(CC_OBJECT_LIGHT_GROUP);
		}
	return cinema::String();
}
// Read/resolve only on the main thread. Export must not migrate a live tag.
inline object_settings::Override ReadObjectOverride(const cinema::BaseContainer& d)
{
	using namespace object_settings;
	if (d.GetInt32(CC_OBJECT_TAG_VERSION) < int(kVersion))
		return Legacy(d.GetBool(CC_TAG_ENABLED, true), d.GetBool(CC_OBJECT_EXCLUDE));
	Override o;
	o.enabled = d.GetBool(CC_TAG_ENABLED, true);
	if (d.GetBool(CC_OBJECT_OVERRIDE_VISIBILITY)) o.groups |= Visibility;
	if (d.GetBool(CC_OBJECT_OVERRIDE_MATTE)) o.groups |= Matte;
	if (d.GetBool(CC_OBJECT_OVERRIDE_GEOMETRY)) o.groups |= Geometry;
	if (d.GetBool(CC_OBJECT_OVERRIDE_ID)) o.groups |= ObjectId;
	if (d.GetBool(CC_OBJECT_OVERRIDE_LIGHTGROUP)) o.groups |= LightGroup;
	if (d.GetBool(CC_OBJECT_OVERRIDE_MOTION)) o.groups |= Motion;
	if (d.GetBool(CC_OBJECT_OVERRIDE_EXCLUSION)) o.groups |= Exclusion;
	o.values.rays = 0;
	const int ids[] = { CC_OBJECT_RAY_CAMERA, CC_OBJECT_RAY_DIFFUSE, CC_OBJECT_RAY_GLOSSY,
		CC_OBJECT_RAY_TRANSMISSION, CC_OBJECT_RAY_VOLUME, CC_OBJECT_RAY_SHADOW };
	for (unsigned i = 0; i < 6; ++i) if (d.GetBool(ids[i], true)) o.values.rays |= 1u << i;
	o.values.holdout = d.GetBool(CC_OBJECT_HOLDOUT);
	o.values.excluded = d.GetBool(CC_OBJECT_EXCLUDE);
	o.values.passId = unsigned(d.GetInt32(CC_OBJECT_PASS_ID));
	o.values.lightGroup = LightGroupHash(d.GetString(CC_OBJECT_LIGHT_GROUP));
	o.values.motionTransform = d.GetBool(CC_OBJECT_MOTION_TRANSFORM, true);
	o.values.motionDeform = d.GetBool(CC_OBJECT_MOTION_DEFORM, true);
	o.values.terminatorGeometry = float(d.GetFloat(CC_OBJECT_TERMINATOR_GEOMETRY, 0.1));
	o.values.terminatorShading = float(d.GetFloat(CC_OBJECT_TERMINATOR_SHADING));
	return o; // Disabled [X] IDs are intentionally never read.
}
inline object_settings::State ResolveObjectSettings(cinema::BaseObject *object,
		const object_settings::State& fallback = object_settings::State{})
{
	object_settings::State result = fallback;
	unsigned resolved = 0;
	for (; object; object = object->GetUp() ? object->GetUp() : object->GetCacheParent())
		if (auto *tag = object->GetTag(kCinecyclesObjectTagId))
			object_settings::Accumulate(result, resolved, ReadObjectOverride(tag->GetDataInstanceRef()));
	return result;
}
inline void InitObjectTag(cinema::BaseContainer& d)
{
	d.SetInt32(CC_OBJECT_TAG_VERSION, object_settings::kVersion);
    d.SetInt32(CC_OBJECT_SEEDED_GROUPS,0);
	d.SetBool(CC_OBJECT_EXCLUDE, false);
	for (int id : { CC_OBJECT_OVERRIDE_VISIBILITY, CC_OBJECT_OVERRIDE_MATTE,
		CC_OBJECT_OVERRIDE_GEOMETRY, CC_OBJECT_OVERRIDE_ID, CC_OBJECT_OVERRIDE_EXCLUSION }) d.SetBool(id, false);
	for (int id : { CC_OBJECT_RAY_CAMERA, CC_OBJECT_RAY_DIFFUSE, CC_OBJECT_RAY_GLOSSY,
		CC_OBJECT_RAY_TRANSMISSION, CC_OBJECT_RAY_VOLUME, CC_OBJECT_RAY_SHADOW }) d.SetBool(id, true);
    d.SetBool(CC_OBJECT_OVERRIDE_PARTICLES,false);
    d.SetInt32(CC_OBJECT_PARTICLE_MODE,CC_OBJECT_PARTICLE_MODE_OPTIMIZED_SPHERES);
    d.SetFloat(CC_OBJECT_PARTICLE_RADIUS_SCALE,1);
    d.SetInt32(CC_OBJECT_PARTICLE_PROTOTYPE_ORDER,0);
    d.SetInt32(CC_OBJECT_PARTICLE_PROTOTYPE_COUNT,0);
 d.SetBool(CC_OBJECT_CURVES_ENABLED,false);
 d.SetFloat(CC_OBJECT_CURVES_ROOT,.1);d.SetFloat(CC_OBJECT_CURVES_TIP,.1);d.SetInt32(CC_OBJECT_CURVES_SHAPE,2);
 d.SetInt32(CC_OBJECT_CURVES_RADIUS_SOURCE,CC_OBJECT_CURVES_RADIUS_HAIR_MATERIAL);d.SetBool(CC_OBJECT_CURVES_ROOT_UV,true);d.SetBool(CC_OBJECT_CURVES_STRAND_COLOR,true);
 d.SetFloat(CC_OBJECT_VOLUME_STEP,0);d.SetFloat(CC_OBJECT_VOLUME_CLIPPING,.001);
 d.SetInt32(CC_OBJECT_VOLUME_SPACE,CC_OBJECT_VOLUME_SPACE_OBJECT);d.SetInt32(CC_OBJECT_VOLUME_PRECISION,CC_OBJECT_VOLUME_PRECISION_HALF);
 // G3b subdivision: Blender defaults (Subdivision Surface modifier + Cycles adaptive subdivision).
 d.SetInt32(CC_OBJECT_SUBD_TYPE,CC_OBJECT_SUBD_TYPE_NONE);d.SetInt32(CC_OBJECT_SUBD_SPACE,CC_OBJECT_SUBD_SPACE_PIXEL);
 d.SetFloat(CC_OBJECT_SUBD_DICING_SCALE,1);d.SetFloat(CC_OBJECT_SUBD_OBJECT_RATE,1);
 d.SetInt32(CC_OBJECT_SUBD_BOUNDARY,CC_OBJECT_SUBD_BOUNDARY_ALL);d.SetInt32(CC_OBJECT_SUBD_UV_SMOOTH,CC_OBJECT_SUBD_UV_BOUNDARIES);
	d.SetBool(CC_OBJECT_HOLDOUT, false);
	d.SetInt32(CC_OBJECT_PASS_ID, 0);
	d.SetBool(CC_OBJECT_OVERRIDE_LIGHTGROUP, false);
	d.SetString(CC_OBJECT_LIGHT_GROUP, cinema::String());
	d.SetBool(CC_OBJECT_OVERRIDE_MOTION, false);
	d.SetBool(CC_OBJECT_MOTION_TRANSFORM, true);
	d.SetBool(CC_OBJECT_MOTION_DEFORM, true);
	d.SetFloat(CC_OBJECT_TERMINATOR_GEOMETRY, 0.1);
	d.SetFloat(CC_OBJECT_TERMINATOR_SHADING, 0);
}
inline void MigrateObjectTag(cinema::BaseContainer& d)
{
	if (d.GetInt32(CC_OBJECT_TAG_VERSION) >= int(object_settings::kVersion)) return;
	const auto legacy = object_settings::Legacy(d.GetBool(CC_TAG_ENABLED, true), d.GetBool(CC_OBJECT_EXCLUDE));
	InitObjectTag(d); // New IDs only; former [X] values never become live parameters.
    d.SetInt32(CC_OBJECT_SEEDED_GROUPS,-1); // Legacy authored values survive later OFF/ON toggles.
	d.SetBool(CC_TAG_ENABLED, legacy.enabled);
	d.SetBool(CC_OBJECT_EXCLUDE, legacy.values.excluded);
	d.SetBool(CC_OBJECT_OVERRIDE_EXCLUSION, (legacy.groups & object_settings::Exclusion) != 0);
}
inline int ObjectOverrideControl(int parameter)
{
  if((parameter>=CC_OBJECT_CURVES_ROOT && parameter<=CC_OBJECT_CURVES_SHAPE)||(parameter>=CC_OBJECT_CURVES_ROOT_UV && parameter<=CC_OBJECT_CURVES_RADIUS_SOURCE))return CC_OBJECT_CURVES_ENABLED;
	if (parameter >= CC_OBJECT_RAY_CAMERA && parameter <= CC_OBJECT_RAY_SHADOW) return CC_OBJECT_OVERRIDE_VISIBILITY;
	if (parameter == CC_OBJECT_HOLDOUT) return CC_OBJECT_OVERRIDE_MATTE;
	if (parameter == CC_OBJECT_TERMINATOR_GEOMETRY || parameter == CC_OBJECT_TERMINATOR_SHADING) return CC_OBJECT_OVERRIDE_GEOMETRY;
	if (parameter == CC_OBJECT_PASS_ID) return CC_OBJECT_OVERRIDE_ID;
	if (parameter == CC_OBJECT_LIGHT_GROUP) return CC_OBJECT_OVERRIDE_LIGHTGROUP;
	if (parameter == CC_OBJECT_MOTION_TRANSFORM || parameter == CC_OBJECT_MOTION_DEFORM) return CC_OBJECT_OVERRIDE_MOTION;
    if (parameter == CC_OBJECT_PARTICLE_MODE || parameter == CC_OBJECT_PARTICLE_RADIUS_SCALE)
        return CC_OBJECT_OVERRIDE_PARTICLES;
	if (parameter == CC_OBJECT_EXCLUDE) return CC_OBJECT_OVERRIDE_EXCLUSION;
	return 0;
}
}
