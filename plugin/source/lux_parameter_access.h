// SPDX-License-Identifier: GPL-3.0-or-later
// Adapted from LuxC4D src/utilities.cpp getParameterLong/Real/Vector/String.
// Copyright Marcus Spranger (abstrax). GPL version 3 or, at your option, later.
// Original notice/provenance: scene_export.cpp and licenses/PROVENANCE.md.
// Native C4D parameters can be computed by GetDParameter and absent from the
// backing BaseContainer. Always use the public parameter path for these values.
#pragma once
#include "c4d.h"

namespace cinecycles::lux
{
inline cinema::Int32
Integer(cinema::C4DAtom& atom, cinema::Int32 id, cinema::Int32 preset = 0)
{
	cinema::GeData value;
	cinema::DescID description;
	description.SetId(cinema::DescLevel(id));
	if (atom.GetParameter(description, value, cinema::DESCFLAGS_GET::NONE))
		return value.GetInt32();
	return preset;
}
inline cinema::Float
Real(cinema::C4DAtom& atom, cinema::Int32 id, cinema::Float preset = 0)
{
	cinema::GeData value;
	cinema::DescID description;
	description.SetId(cinema::DescLevel(id));
	if (atom.GetParameter(description, value, cinema::DESCFLAGS_GET::NONE) &&
			value.GetType() != cinema::DA_NIL)
		return value.GetFloat();
	return preset;
}
inline cinema::Vector
Vector(cinema::C4DAtom& atom, cinema::Int32 id)
{
	cinema::GeData value;
	cinema::DescID description;
	description.SetId(cinema::DescLevel(id));
	if (atom.GetParameter(description, value, cinema::DESCFLAGS_GET::NONE))
		return value.GetVector();
	return cinema::Vector(0);
}
inline cinema::String
Text(cinema::C4DAtom& atom, cinema::Int32 id)
{
	cinema::GeData value;
	cinema::DescID description;
	description.SetId(cinema::DescLevel(id));
	if (atom.GetParameter(description, value, cinema::DESCFLAGS_GET::NONE))
		return value.GetString();
	return cinema::String();
}
}
