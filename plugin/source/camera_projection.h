// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Native C4D / RS camera projection -> Cyclex projection (shared/scene_delta_wire.h camera_lens).
// Shared by the exporter and the Cyclex Camera tag (Override OFF display / first ON seed).
#include "c4d.h"
#include "ocamera.h"
#include "orscamera.h"
#include "lux_parameter_access.h"
#include "../res/description/tcccamera.h"

namespace cinecycles
{
struct CameraLens
{
	cinema::Int32 projection = CC_CAMERA_NATIVE;
	cinema::Float orthoWidth = 1024; // C4D units across the frame width
	cinema::Float fisheyeFov = 3.141592653589793, fisheyeLens = 10.5;
	cinema::Float latMin = -1.5707963267948966, latMax = 1.5707963267948966;
	cinema::Float lonMin = -3.141592653589793, lonMax = 3.141592653589793;
};
// Angles are stored as radians (UNIT DEGREE). A value beyond one turn can only be degrees.
inline cinema::Float CameraAngle(cinema::Float value)
{
	return (value > 6.2842 || value < -6.2842) ? value * 0.017453292519943295 : value;
}
// C4D parallel projection: frame width = 1024 / Zoom (LuxC4D uses the same 512/zoom half window).
inline cinema::Float OrthoWidthFromZoom(cinema::Float zoom)
{
	return zoom > 1e-9 && zoom < 1e9 ? 1024.0 / zoom : 1024.0;
}
// false = projection has no Cycles equivalent; reason names the source setting.
inline cinema::Bool NativeCameraLens(cinema::BaseObject *camera, CameraLens& lens, cinema::String *reason = nullptr)
{
	using namespace cinema;
	lens = CameraLens();
	auto fail = [&](const String& text) { if (reason) *reason = text; return false; };
	if (!camera) return fail("No camera."_s);
	if (camera->IsInstanceOf(Orscamera))
	{
		const Int32 p = lux::Integer(*camera, RSCAMERAOBJECT_PROJECTION, RSCAMERAOBJECT_PROJECTION_PERSPECTIVE);
		switch (p)
		{
			case RSCAMERAOBJECT_PROJECTION_PERSPECTIVE: return true;
			case RSCAMERAOBJECT_PROJECTION_ORTHOGRAPHIC:
				lens.projection = CC_CAMERA_ORTHOGRAPHIC;
				lens.orthoWidth = OrthoWidthFromZoom(lux::Real(*camera, RSCAMERAOBJECT_ORTHOGRAPHIC_ZOOM, 1));
				return true;
			case RSCAMERAOBJECT_PROJECTION_SPHERICAL: lens.projection = CC_CAMERA_PANORAMA; return true;
			case RSCAMERAOBJECT_PROJECTION_FISHEYE:
			{
				lens.projection = CC_CAMERA_FISHEYE_EQUIDISTANT;
				const Float fov = CameraAngle(lux::Real(*camera, RSCAMERAOBJECT_FISHEYE_ANGLE_OF_VIEW, 3.141592653589793));
				if (fov > 0 && fov <= 6.283185307179586) lens.fisheyeFov = fov;
				return true;
			}
			case RSCAMERAOBJECT_PROJECTION_CYLINDRICAL:
			{
				if (lux::Integer(*camera, RSCAMERAOBJECT_CYLINDRICAL_ORTHOGRAPHIC, 0))
					return fail("RS Cylindrical with vertical Orthographic has no Cycles equivalent; use a Cyclex Camera tag Lens Override."_s);
				lens.projection = CC_CAMERA_CYLINDRICAL;
				const Float x = CameraAngle(lux::Real(*camera, RSCAMERAOBJECT_CYLINDRICAL_ANGLE_OF_VIEW_X, 3.141592653589793));
				const Float y = CameraAngle(lux::Real(*camera, RSCAMERAOBJECT_CYLINDRICAL_ANGLE_OF_VIEW_Y, 1.5707963267948966));
				if (x > 0 && x <= 6.283185307179586) { lens.lonMin = -x * .5; lens.lonMax = x * .5; }
				if (y > 0 && y < 3.14) { lens.latMin = -y * .5; lens.latMax = y * .5; }
				else { lens.latMin = -0.7853981633974483; lens.latMax = 0.7853981633974483; }
				return true;
			}
			case RSCAMERAOBJECT_PROJECTION_STEREO_SPHERICAL:
				return fail("RS Stereo Spherical needs two eye renders (not supported); use Spherical."_s);
			default:
				return fail("RS side/isometric/dimetric projections are not supported; use Perspective or Orthographic."_s);
		}
	}
	const Int32 p = camera->IsInstanceOf(Ocamera) ? static_cast<CameraObject *>(camera)->GetProjection() :
		lux::Integer(*camera, CAMERA_PROJECTION, -1);
	if (p == Pperspective) return true;
	if (p == Pparallel)
	{
		lens.projection = CC_CAMERA_ORTHOGRAPHIC;
		lens.orthoWidth = OrthoWidthFromZoom(lux::Real(*camera, CAMERA_ZOOM, 1));
		return true;
	}
	if (p == Pspherical)
	{
		if (lux::Integer(*camera, CAMERAOBJECT_SPC_PROJECTION_MAPPING, SPC_MAPPING_LATLONG) != SPC_MAPPING_LATLONG)
			return fail("Spherical camera cubic mappings are not supported; use Lat-Long."_s);
		if (lux::Integer(*camera, CAMERAOBJECT_SPC_STEREO_MODE, CAMERAOBJECT_SPC_STEREO_MONO) != CAMERAOBJECT_SPC_STEREO_MONO)
			return fail("Spherical stereo needs two eye renders (not supported); set Stereo to Mono."_s);
		lens.projection = CC_CAMERA_PANORAMA;
		if (!lux::Integer(*camera, CAMERAOBJECT_SPC_FULL_RANGE_ENABLE, 1))
		{
			const Float lonMin = CameraAngle(lux::Real(*camera, CAMERAOBJECT_SPC_LONG_MIN, lens.lonMin));
			const Float lonMax = CameraAngle(lux::Real(*camera, CAMERAOBJECT_SPC_LONG_MAX, lens.lonMax));
			const Float latMin = CameraAngle(lux::Real(*camera, CAMERAOBJECT_SPC_LAT_MIN, lens.latMin));
			const Float latMax = CameraAngle(lux::Real(*camera, CAMERAOBJECT_SPC_LAT_MAX, lens.latMax));
			if (lonMin < lonMax && lonMin >= -6.2832 && lonMax <= 6.2832) { lens.lonMin = lonMin; lens.lonMax = lonMax; }
			if (latMin < latMax && latMin >= -1.5708 && latMax <= 1.5708) { lens.latMin = latMin; lens.latMax = latMax; }
		}
		return true;
	}
	return fail("Only Perspective, Parallel and Spherical (Lat-Long) Cinema projections are supported; side/axonometric views are not."_s);
}
inline void TagCameraLens(const cinema::BaseContainer& d, CameraLens& lens)
{
	lens = CameraLens();
	lens.projection = d.GetInt32(CC_CAMERA_PROJECTION);
	lens.orthoWidth = d.GetFloat(CC_CAMERA_ORTHO_WIDTH, 1024);
	lens.fisheyeFov = d.GetFloat(CC_CAMERA_FISHEYE_FOV, 3.141592653589793);
	lens.fisheyeLens = d.GetFloat(CC_CAMERA_FISHEYE_LENS, 10.5);
	lens.latMin = d.GetFloat(CC_CAMERA_LAT_MIN, -1.5707963267948966);
	lens.latMax = d.GetFloat(CC_CAMERA_LAT_MAX, 1.5707963267948966);
	lens.lonMin = d.GetFloat(CC_CAMERA_LON_MIN, -3.141592653589793);
	lens.lonMax = d.GetFloat(CC_CAMERA_LON_MAX, 3.141592653589793);
}
}
