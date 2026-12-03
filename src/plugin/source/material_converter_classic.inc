// SPDX-License-Identifier: GPL-3.0-or-later
// Public SDK Material/ReflectionLayer/GetParameter, not a second shader engine.
// Classic bitmap recovery after the ready SDK exchange. No shader evaluation,
// baking, source mutation, filename-role guessing or recursive bitmap selection.
static maxon::Result<GeData> NativeParameter(BaseList2D *owner, Int32 id)
{
	iferr_scope;
	GeData value;
	if (!owner->GetParameter(CreateDescID(DescLevel(id)), value, DESCFLAGS_GET::NONE))
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,
			"Cannot read native material parameter "_s + maxon::String::IntToString(id));
	return value;
}
static maxon::Result<Float> NativeNumber(BaseList2D *owner, Int32 id)
{
	iferr_scope;
	const auto value = NativeParameter(owner, id) iferr_return;
	if (value.GetType() != DA_REAL && value.GetType() != DA_LONG)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Native material number has an unexpected datatype."_s);
	return value.GetType() == DA_LONG ? Float(value.GetInt32()) : value.GetFloat();
}
static maxon::Result<Int32> NativeInteger(BaseList2D *owner, Int32 id)
{
	iferr_scope;
	const auto value = NativeParameter(owner, id) iferr_return;
	if (value.GetType() != DA_LONG)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Native material enum/flag has an unexpected datatype."_s);
	return value.GetInt32();
}
static maxon::Result<Vector> NativeColor(BaseList2D *owner, Int32 id)
{
	iferr_scope;
	const auto value = NativeParameter(owner, id) iferr_return;
	if (value.GetType() != DA_VECTOR)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Native material color has an unexpected datatype."_s);
	return value.GetVector();
}
static maxon::Result<BaseShader *> NativeShader(Plan& p, Int32 id)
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
static Field *Target(Plan& p, const maxon::Id& source)
{
	for (auto& field : p.fields)
	{
		if (field.source == source)
			return &field;
	}
	return nullptr;
}
static void TextureNote(Plan& p, const String& text)
{
	p.details += String("  [IMAGE] ") + text + String("\n");
 iferr(p.notices.Append(ReaderNotice{false,p.diagnosticLayer,p.diagnosticParameter,p.diagnosticPath,text})){p.diagnosticFailure=err;}
}
#include "material_reader_classic.inc"
static maxon::Result<void> RecoverClassicImages(Plan&) { return maxon::OK; }
