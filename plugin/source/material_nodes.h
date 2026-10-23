// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "c4d_basematerial.h"

namespace cinecycles
{
struct MaterialValues
{
	cinema::Vector color = cinema::Vector(0.8), emission = cinema::Vector(0);
	cinema::Bool principled = false;
	cinema::Float emissionStrength = 1;
	cinema::Float roughness = 0.5, metallic = 0, ior = 1.5, specular = 0.5, transmission = 0, alpha = 1;
};
maxon::Result<cinema::Bool>
ReadCinecyclesMaterial(cinema::BaseMaterial *material, MaterialValues& values, cinema::String& error);
cinema::Bool
RegisterMaterialCommands();
}
