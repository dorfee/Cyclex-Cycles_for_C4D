// SPDX-License-Identifier: GPL-3.0-or-later
// Included in material_nodes.cpp. Ready Maxon GraphNode connections/URLs;
// portable description consumed by Cycles' ImageTextureNode, not a new sampler.
namespace
{
const char *const kPrincipledInputs[] = { "base_color", "emission_color", "roughness", "metallic",
	"ior", "specular", "transmission", "alpha", "emission_strength" };
maxon::Result<maxon::GraphNode> ImageSource(const maxon::GraphNode& input)
{
	iferr_scope;
	maxon::GraphNode result;
	input.GetConnections(maxon::PORT_DIR::INPUT,
		[&](const maxon::GraphConnection& wire) -> maxon::Result<Bool>
		{
			// INHIBIT is the SDK's muted wire (example.nodes/create_node_material).
			if (wire.second[maxon::Wires::INHIBIT] != maxon::WIRE_MODE::NONE) return true;
			if (result.IsValid())
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Multiple active material input wires."_s);
			result = wire.first;
			return true;
		}) iferr_return;
	return result;
}
maxon::Result<UInt32> ImageOption(const maxon::GraphNode& node, const char *port,
	const char *const *choices, UInt32 count)
{
	iferr_scope;
	const auto v = Value<maxon::InternedId>(node, port) iferr_return;
	for (UInt32 i = 0; i < count; ++i) if (v == maxon::InternedId(choices[i])) return i;
	return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Unsupported image option."_s);
}
}
maxon::Result<Bool> ReadCinecyclesGraph(BaseMaterial *material, BaseDocument *doc,
	MaterialGraphData& result, String& error, maxon::BaseArray<MaterialImagePath> *paths)
{
	iferr_scope_handler
	{
		error = String("Material '") + (material ? material->GetName() : String("<missing>")) +
			String("': ") + String(err.ToString());
		return err;
	};
	if (!GeIsMainThread()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,
		"Cinecycles material graph/path capture requires the C4D main thread."_s);
	if (!material) return false;
	auto *nm = static_cast<NodeMaterial *>(material);
	if (!nm->HasSpace(kSpace)) return false;
	const auto& graph = nm->GetGraph(kSpace) iferr_return;
	maxon::NodePath endPath;
	nm->GetMaterialNodePath(kSpace, endPath) iferr_return;
	if (endPath.IsEmpty()) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "No Cinecycles surface."_s);
	const auto end = graph.GetNode(endPath);
	const auto asset = end.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
	if (asset.Get<0>() != kSurface)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Unsupported Cinecycles surface."_s);
	result.uniform = ReadNode(end, true) iferr_return;
	maxon::BaseArray<maxon::GraphNode> sources;
	struct Link { UInt32 from, output, socket, target = 1; };
	maxon::BaseArray<Link> links;
	for (UInt32 socket = 1; socket <= 9; ++socket)
	{
		const auto input = end.GetInputs().FindChild(maxon::Id(kPrincipledInputs[socket - 1])) iferr_return;
		const auto upstream = ImageSource(input) iferr_return;
		if (!upstream.IsValid()) continue;
		const auto node = upstream.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
		const auto id = node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
		if (id.Get<0>() != maxon::Id("org.cinecycles.node.image"))
		{
			// Retain ready SDK constant-node evaluation. Varying graphs outside the
			// allowlist fail explicitly; no silent substitution with socket defaults.
			if (socket <= 2)
			{
				const auto c = Value<maxon::Color>(end, kPrincipledInputs[socket - 1]) iferr_return;
				(socket == 1 ? result.uniform.color : result.uniform.emission) = Vector(c.r, c.g, c.b);
			}
			else
			{
				const Float v = Value<Float>(end, kPrincipledInputs[socket - 1]) iferr_return;
				Float *parameters[] = { &result.uniform.roughness, &result.uniform.metallic, &result.uniform.ior,
					&result.uniform.specular, &result.uniform.transmission, &result.uniform.alpha, &result.uniform.emissionStrength };
				*parameters[socket - 3] = v;
			}
			continue;
		}
		UInt32 index = 0;
		while (index < UInt32(sources.GetCount()) && sources[index] != node) ++index;
		if (index == UInt32(sources.GetCount()))
		{
			if (sources.GetCount() >= delta::material::kMaxNodes - 1)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Too many image nodes."_s);
			sources.Append(node) iferr_return;
			auto& image = result.images.Append() iferr_return;
			image.id = index + 2;
			const auto url = Value<maxon::Url>(node, "filename") iferr_return;
			if (url.IsPopulated())
			{
				const Bool relative = url.GetScheme() == maxon::URLSCHEME_RELATIVE;
				if (!relative && url.GetScheme() != maxon::URLSCHEME_FILESYSTEM)
					return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Image Texture needs a local file. Resolve asset/remote URLs first."_s);
				const Filename source = maxon::MaxonConvert(url);
				const Filename directory = doc ? doc->GetDocumentPath() : Filename();
				Bool cached = false;
				if (paths) for (const auto& entry : *paths)
					if (entry.source == source.GetString() && entry.document == directory.GetString() && entry.relative == relative)
					{ image.filename = entry.resolved; cached = true; break; }
				if (!cached)
				{
					Filename resolved;
					if (GenerateTexturePath(directory, source, Filename(), &resolved)) image.filename = resolved.GetString();
					else if (!relative) image.filename = source.GetString();
					else if (directory.IsPopulated()) image.filename = (directory + source).GetString();
					else return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Cannot resolve relative image in an unsaved document. Choose an absolute file path."_s);
					// Missing absolute files are handled by Cycles' ready placeholder.
					if (paths)
					{
						auto& entry = paths->Append() iferr_return;
						entry.source = source.GetString(); entry.document = directory.GetString();
						entry.relative = relative; entry.resolved = image.filename;
					}
				}
			}
			const char *colors[] = { "auto", "srgb", "non_color", "linear_srgb" };
			const char *filters[] = { "closest", "linear", "cubic", "smart" };
			const char *extend[] = { "repeat", "extend", "clip", "mirror" };
			const char *alpha[] = { "auto", "straight", "premultiplied", "channel_packed", "ignore" };
			image.colorspace = ImageOption(node, "colorspace", colors, 4) iferr_return;
			image.interpolation = ImageOption(node, "interpolation", filters, 4) iferr_return;
			image.extension = ImageOption(node, "extension", extend, 4) iferr_return;
			image.alpha = ImageOption(node, "alpha_mode", alpha, 5) iferr_return;
		}
		UInt32 output = 0;
		if (upstream.GetId() == maxon::InternedId("alpha")) output = 1;
		else if (upstream.GetId() == maxon::InternedId("value")) output = 2;
		else if (upstream.GetId() != maxon::InternedId("color"))
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Unsupported Image Texture output."_s);
		links.Append(Link{ index + 2, output, socket }) iferr_return;
	}
	// Auto is role-based. An image shared between color and data sockets needs
	// an explicit user choice (or two nodes); never silently reinterpret it.
	for (auto& image : result.images)
		if (!image.colorspace)
		{
			Bool color = false, data = false;
			for (const auto& link : links) if (link.from == image.id && link.output != 1)
				(link.socket <= 2 ? color : data) = true;
			if (color && data) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,
				"One Auto image feeds color and data channels. Choose Color Space explicitly or use two Image Texture nodes."_s);
			// Color Auto is resolved by ready Cycles/OIIO metadata and bit depth,
			// not guessed from the file extension. Numeric slots always use Data.
			image.colorspace = data || !color ? 2 : 0;
		}
	namespace m = delta::material;
	const UInt32 authoredNodes = UInt32(sources.GetCount()) + 1;
	UInt32 nodes = authoredNodes;
	for (auto& image : result.images)
	{
		for (auto& link : links) if (link.from == image.id && link.output == 2)
		{
			if (!image.valueNode) image.valueNode = ++nodes;
			link.from = image.valueNode; link.output = 0;
		}
		if (image.valueNode) links.Append(Link{ image.id, 0, 1, image.valueNode }) iferr_return;
	}
	if (nodes > m::kMaxNodes) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Too many texture/value nodes."_s);
	const UInt32 count = UInt32(links.GetCount());
	result.structure.Resize(m::kHeader + nodes * m::kNode + count * m::kLink) iferr_return;
	auto *p = result.structure.GetFirst();
	ClearMem(p, result.structure.GetCount());
	delta::W32(p, m::kVersion); delta::W32(p + 4, nodes); delta::W32(p + 8, count); delta::W32(p + 12, 1);
	for (UInt32 i = 0; i < nodes; ++i)
	{
		delta::W32(p + m::kHeader + i * m::kNode, i + 1);
		delta::W32(p + m::kHeader + i * m::kNode + 4, i ? (i < authoredNodes ? m::ImageTexture : m::RgbToBw) : m::Principled);
	}
	for (UInt32 i = 0; i < count; ++i)
	{
		auto *link = p + m::kHeader + nodes * m::kNode + i * m::kLink;
		delta::W32(link, links[i].from); delta::W32(link + 4, links[i].output);
		delta::W32(link + 8, links[i].target); delta::W32(link + 12, links[i].socket);
	}
	delta::W64(p + 16, m::StructureHash(p, UInt32(result.structure.GetCount())));
	return true;
}
