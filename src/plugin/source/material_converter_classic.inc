// SPDX-License-Identifier: GPL-3.0-or-later
// Public SDK Material/ReflectionLayer/GetParameter, not a second shader engine.
// Classic bitmap recovery after the ready SDK exchange. No shader evaluation,
// baking, source mutation, filename-role guessing or recursive bitmap selection.
{
	iferr_scope;
	GeData value;
	if (!owner->GetParameter(CreateDescID(DescLevel(id)), value, DESCFLAGS_GET::NONE))
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,
			"Cannot read native material parameter "_s + maxon::String::IntToString(id));
	return value;
}
{
	iferr_scope;
	const auto value = NativeParameter(owner, id) iferr_return;
	if (value.GetType() != DA_REAL && value.GetType() != DA_LONG)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Native material number has an unexpected datatype."_s);
	return value.GetType() == DA_LONG ? Float(value.GetInt32()) : value.GetFloat();
}
{
	iferr_scope;
	const auto value = NativeParameter(owner, id) iferr_return;
	if (value.GetType() != DA_LONG)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Native material enum/flag has an unexpected datatype."_s);
	return value.GetInt32();
}
{
	iferr_scope;
	const auto value = NativeParameter(owner, id) iferr_return;
	if (value.GetType() != DA_VECTOR)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Native material color has an unexpected datatype."_s);
	return value.GetVector();
}
{
	iferr_scope;
	const auto value = NativeParameter(p.source, id) iferr_return;
	if (value.GetType() == DA_NIL)
		return nullptr;
	if (value.GetType() != DA_ALIASLINK)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Native texture slot is not a shader link."_s);
	auto *node = value.GetLink(p.source->GetDocument());
	if (node && !node->IsInstanceOf(Xbase))
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Native texture slot links a non-shader entity."_s);
	return static_cast<BaseShader *>(node);
}
{
	for (auto& field : p.fields)
	{
		if (field.source == source)
			return &field;
	}
	return nullptr;
}
{
	p.details += String("  [IMAGE] ") + text + String("\n");
 iferr(p.notices.Append(ReaderNotice{false,p.diagnosticLayer,p.diagnosticParameter,p.diagnosticPath,text})){p.diagnosticFailure=err;}
}
#include "material_reader_classic.inc"
