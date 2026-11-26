// SPDX-License-Identifier: GPL-3.0-or-later
// SDK GetAllAssets + owned BaseShader traversal. Collect references, not pixels.
static maxon::Url SourceImageReference(const Plan& p, const maxon::Url& source)
{
	auto url = source;
	if (url.GetScheme() == maxon::URLSCHEME_FILESYSTEM || url.GetScheme() == maxon::URLSCHEME_RELATIVE)
	{
		const Filename directory = p.source->GetDocument() ? p.source->GetDocument()->GetDocumentPath() : Filename();
		Filename resolved;
		if (GenerateTexturePath(directory, cinema::MaxonConvert(url), Filename(), &resolved))
			url = cinema::MaxonConvert(resolved, MAXONCONVERTMODE::NONE);
		// A missing file is still a reference worth preserving. Do not erase it.
	}
	return url;
}
static maxon::Result<void> RememberImage(Plan& p, const maxon::Url& source, const String& label)
{
	iferr_scope;
	if (source.IsEmpty()) return maxon::OK;
	const auto url = SourceImageReference(p, source);
	for (auto& image : p.sourceImages)
	{
		if (image.url != url)
			continue;
		if (image.label != label)
			image.label += String("; ") + label;
		return maxon::OK;
	}
	auto& image = p.sourceImages.Append() iferr_return;
	image.url = url;
	image.label = label;
	return maxon::OK;
}
static maxon::Result<void> OwnedShaderImages(Plan& p, BaseShader *shader, UInt32 depth = 0)
{
	iferr_scope;
	if (depth > 256)
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Material shader hierarchy is too deep for image inventory."_s);
	for (; shader; shader = shader->GetNext())
	{
		if (shader->IsInstanceOf(Xbitmap))
		{
			GeData value;
			if (shader->GetParameter(ConstDescIDLevel(BITMAPSHADER_FILENAME), value, DESCFLAGS_GET::NONE) && value.GetType() == DA_FILENAME)
				{ RememberImage(p, cinema::MaxonConvert(value.GetFilename(), MAXONCONVERTMODE::NONE),
					String("Owned Bitmap / ") + shader->GetName()) iferr_return; }
		}
		OwnedShaderImages(p, shader->GetDown(), depth + 1) iferr_return;
	}
	return maxon::OK;
}
static Bool OwnedByMaterial(BaseList2D *owner, BaseMaterial *material)
{
	for (UInt32 depth = 0; owner && depth < 256; ++depth)
	{
		if (owner == material)
			return true;
		if (!owner->IsInstanceOf(Xbase))
			return false;
		auto *parent = owner->GetMain();
		if (parent == owner)
			return false;
		owner = parent;
	}
	return false;
}
static maxon::Result<void> StoredImagePorts(Plan& p, const maxon::GraphNode& port, const String& space, UInt32 depth)
{
	iferr_scope;
	if (!port.IsValid())
		return maxon::OK;
	if (depth > 256)
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Material image port hierarchy is too deep."_s);
	if (port.GetKind() == maxon::NODE_KIND::INPORT)
	{
		const auto value = port.GetValue(maxon::PortValue, maxon::DataType::DefaultValue()) iferr_return;
		maxon::Url url;
		if (value.GetType().Is<maxon::Url>())
		{
			url = value.Get<maxon::Url>() iferr_return;
		}
		else { if ((port.GetId() == maxon::Id("path") || port.GetId() == maxon::Id("filename") || port.GetId() == maxon::Id("url")) && value.GetType().Is<maxon::String>())
		{
			const auto path = value.Get<maxon::String>() iferr_return;
			if (path.IsPopulated())
				url = cinema::MaxonConvert(Filename(String(path)), MAXONCONVERTMODE::NONE);
		} }
		RememberImage(p, url, String("Source graph / ") + space + String(" / ") + String(port.GetPath().ToString())) iferr_return;
	}
	port.GetChildren([&](const maxon::GraphNode& child) -> maxon::Result<Bool>
	{
		iferr_scope;
		StoredImagePorts(p, child, space, depth + 1) iferr_return;
		return true;
	}) iferr_return;
	return maxon::OK;
}
static maxon::Result<void> StoredGraphImages(Plan& p, const maxon::GraphNode& node, const String& space, UInt32 depth = 0)
{
	iferr_scope;
	if (depth > 256)
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Material node hierarchy is too deep for image inventory."_s);
	const auto inputs = node.GetInputs() iferr_return;
	StoredImagePorts(p, inputs, space, 0) iferr_return;
	node.GetChildren([&](const maxon::GraphNode& child) -> maxon::Result<Bool>
	{
		iferr_scope;
		StoredGraphImages(p, child, space, depth + 1) iferr_return;
		return true;
	}, maxon::NODE_KIND::NODE) iferr_return;
	return maxon::OK;
}
static maxon::Result<void> CollectSourceImages(Plan& p, const maxon::BaseArray<AssetEntry>& assets, Bool includeOwnSpace=false)
{
	iferr_scope;
	for (const auto& entry : assets)
	{
		if (!OwnedByMaterial(entry._owner, p.source))
			continue;
		String label = String("Source / ") + entry._owner->GetName() + String(" / parameter ") + String::IntToString(entry._paramId);
		if (entry._nodeSpace.IsPopulated())
			label += String(" / ") + String(entry._nodeSpace.ToString()) + String(" / ") + String(entry._nodePath);
		RememberImage(p, cinema::MaxonConvert(entry._filename, MAXONCONVERTMODE::NONE), label) iferr_return;
	}
	// Includes unused and disabled classic shaders; do not depend on the source
	// exporter considering them active. Nested Layer/Fusion bitmaps stay loose.
	OwnedShaderImages(p, p.source->GetFirstShader()) iferr_return;
	// Stored values only, never evaluate/bake a source graph. This also keeps
	// image nodes which are unconnected and absent from the exporter result.
	const auto spaces = p.source->GetAllNimbusRefs() iferr_return;
	for (const auto& space : spaces)
	{
		if (space.GetKey() == kSpace && !includeOwnSpace)
			continue;
		const auto& graph = static_cast<NodeMaterial *>(p.source)->GetGraph(space.GetKey()) iferr_return;
		StoredGraphImages(p, graph.GetViewRoot(), String(space.GetKey().ToString())) iferr_return;
	}
	return maxon::OK;
}
static void ImagesOnly(Plan& p)
{
	p.fields.Reset();
	p.expressions.Reset();
	p.retainedBranches.Reset();
	p.displacement = -1;
	p.imageCount = 0;
	p.imagesOnly = true;
	p.supported = true;
	p.details += "  [IMAGES ONLY] Source shading could not be transferred under these options. All collected files are retained as unconnected nodes in a new copy; source and assignments are preserved.\n"_s;
}
