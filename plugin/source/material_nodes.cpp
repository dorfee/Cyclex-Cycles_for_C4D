// Native node integration adapted from Maxon example.nodes/source/space and
// command/create_node_material.cpp. Copyright MAXON Computer GmbH (2022).
// SDK example terms retained; new Cinecycles glue GPL-3.0-or-later.
// See licenses/PROVENANCE.md. No Redshift dependency or shader implementation.
#include "material_nodes.h"
#include "material_nodes_components.h"
#include "plugin_ids.h"
#include "mmaterial.h"
#include "maxon/application.h"
#include "maxon/datadescriptiondefinitiondatabase.h"
#include "maxon/datadescription_node_spaces.h"
#include "maxon/graph_helper.h"
#include "maxon/nodeslib.h"
#include "maxon/nodetemplate.h"
#include "maxon/derived_nodeattributes.h"
#include <chrono>
#include "../../shared/material_graph_wire.h"

namespace cinecycles
{
using namespace cinema;
namespace
{
const maxon::Id kSpace = maxon::Id("org.cinecycles.nodespace");
const maxon::Id kSurface = maxon::Id("org.cinecycles.node.principled");
const maxon::Id kStandardSurface = maxon::Id("org.cinecycles.node.standard_surface");
Bool IsCinecyclesSurface(const maxon::Id& asset)
{
	return asset == kSurface || asset == kStandardSurface;
}
const maxon::Id kDatabase = maxon::Id("org.cinecycles.nodes.module");
maxon::GenericData g_spaceRegistration;
maxon::nodes::NodeSystemClass g_nodeClass;
Bool g_spaceReady = false;
Bool g_databaseRegistered = false;
const char *g_spaceInitStep = "not initialized";
maxon::String g_spaceInitError;

maxon::IllegalArgumentError
RejectMaterialInput(Bool *rejected, const maxon::String& message)
{
	if (rejected) *rejected = true;
	return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, message);
}
template<typename T>
maxon::Result<T>
Value(const maxon::GraphNode& node, const char *id, Bool defaults = false, Bool *rejected = nullptr)
{
	iferr_scope;
	const maxon::GraphNode port = node.GetInputs().FindChild(maxon::Id(id)) iferr_return;
	if (!port.IsValid())
		return RejectMaterialInput(rejected, "Missing Cinecycles material port."_s);
	if (defaults)
	{
		const auto stored = port.GetPortValue<T>() iferr_return;
		if (stored) return stored.GetValueOrDefault();
	}
	// SDK graph evaluation resolves upstream constant nodes and conversions.
	// Do not reject a connection that already has an effective value.
	const auto value = port.GetEffectivePortValue<T>() iferr_return;
	if (!value)
		return RejectMaterialInput(rejected, "This shader input has no constant value. Texture and varying shader graphs need a later adapter."_s);
	return value.GetValueOrDefault();
}
maxon::Result<MaterialValues>
ReadNode(const maxon::GraphNode& node, Bool defaults = false, Bool *rejected = nullptr)
{
	iferr_scope;
	MaterialValues v;
	v.principled = true;
	const maxon::Color color = Value<maxon::Color>(node, "base_color", defaults, rejected) iferr_return;
	const maxon::Color emission = Value<maxon::Color>(node, "emission_color", defaults, rejected) iferr_return;
	const Float strength = Value<Float>(node, "emission_strength", defaults, rejected) iferr_return;
	if (!(strength >= 0 && strength <= 1.0e9))
		return RejectMaterialInput(rejected, "Invalid emission strength."_s);
	v.color = Vector(color.r, color.g, color.b);
	v.emission = Vector(emission.r, emission.g, emission.b);
	v.emissionStrength = strength;
	v.roughness = Value<Float>(node, "roughness", defaults, rejected) iferr_return;
	v.metallic = Value<Float>(node, "metallic", defaults, rejected) iferr_return;
	v.ior = Value<Float>(node, "ior", defaults, rejected) iferr_return;
	v.specular = Value<Float>(node, "specular", defaults, rejected) iferr_return;
	v.transmission = Value<Float>(node, "transmission", defaults, rejected) iferr_return;
	v.alpha = Value<Float>(node, "alpha", defaults, rejected) iferr_return;
	return v;
}
class CreateMaterialCommand final : public CommandData
{
	Bool _standard = false;
public:
	explicit CreateMaterialCommand(Bool standard = false) : _standard(standard) {}
	Bool Execute(BaseDocument *doc, GeDialog *) override
	{
		iferr_scope_handler
		{
			GePrint(String("Cinecycles material: ") + String(err.ToString()));
			MessageDialog("Could not create Cinecycles material. See the Console for details."_s);
			return false;
		};
		if (!doc)
			return false;
		if (!g_spaceReady)
		{
			GePrint(String("Cinecycles node space initialization failed at ") + String(g_spaceInitStep) +
				String(": ") + String(g_spaceInitError));
			MessageDialog("Cinecycles node space is unavailable. See the Console for the initialization error."_s);
			return false;
		}
		BaseMaterial *material = BaseMaterial::Alloc(Mmaterial);
		if (!material)
			return false;
		Bool inserted = false;
		finally
		{
			if (!inserted)
				BaseMaterial::Free(material);
		};
		auto *nodeMaterial = static_cast<NodeMaterial *>(material);
		if (_standard)
		{
			// Public SDK CreateEmptyGraph + transaction; no throw-away Principled.
			nodeMaterial->CreateEmptyGraph(kSpace) iferr_return;
			const auto& graph = nodeMaterial->GetGraph(kSpace) iferr_return;
			auto transaction = graph.BeginTransaction() iferr_return;
			const auto templ = maxon::nodes::NodesLib::LoadTemplate(
				maxon::AssetInterface::GetBuiltinRepository(), kStandardSurface) iferr_return;
			graph.AddChild(maxon::Id("standard_surface"), templ) iferr_return;
			transaction.Commit() iferr_return;
		}
		else
		{
			nodeMaterial->CreateDefaultGraph(kSpace) iferr_return;
		}
		material->SetName(_standard ? "Cycles C"_s : "Cycles B"_s);
		doc->StartUndo();
		doc->InsertMaterial(material);
		inserted = true;
		doc->AddUndo(UNDOTYPE::NEWOBJ, material);
		doc->SetActiveMaterial(material);
		doc->EndUndo();
		material->Message(MSG_UPDATE);
		EventAdd();
		return true;
	}
};
}

maxon::Result<Bool>
ReadCinecyclesMaterial(BaseMaterial *material, MaterialValues& values, String& error, Bool graphDefaults)
{
	iferr_scope_handler
	{
		error = String("Material '");
		error += material ? material->GetName() : String("<missing>");
		error += String("': ");
		error += String(err.ToString());
		return err;
	};
	if (!material)
		return false;
	auto *nodeMaterial = static_cast<NodeMaterial *>(material);
	if (!nodeMaterial->HasSpace(kSpace))
		return false;
	const auto& graph = nodeMaterial->GetGraph(kSpace) iferr_return;
	maxon::NodePath end;
	nodeMaterial->GetMaterialNodePath(kSpace, end) iferr_return;
	if (end.IsEmpty())
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "No Cinecycles surface end node."_s);
	const maxon::GraphNode node = graph.GetNode(end);
	const auto asset = node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
	if (!IsCinecyclesSurface(asset.Get<0>()))
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Unsupported Cinecycles surface node."_s);
	if (!graphDefaults)
	{
		MaterialGraphData authored;
		ReadCinecyclesGraph(material, material->GetDocument(), authored, error) iferr_return;
		if (!authored.images.IsEmpty()) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,
			"Image Texture is available in incremental Cinecycles IPR. The legacy offline snapshot does not carry shader graphs yet."_s);
		values = authored.uniform;
		return true;
	}
	values = ReadNode(node, graphDefaults) iferr_return;
	return true;
}

#include "material_image_paths.inc"
#include "material_image_export.inc"

MAXON_METHOD maxon::Result<void>
MaterialNodeSpace::Init(maxon::DataDictionary data)
{
	iferr_scope;
	data.Set(maxon::nodes::NODESPACE::SPACEID, kSpace) iferr_return;
	data.Set(maxon::nodes::NODESPACE::SPACENAME, "Cinecycles"_s) iferr_return;
	maxon::BaseArray<maxon::Int> renderers;
	renderers.Append(kCinecyclesRendererId) iferr_return;
	data.Set(maxon::nodes::NODESPACE::RENDERERS, renderers) iferr_return;
	data.Set(maxon::nodes::NODESPACE::NODESYSTEMCLASS, g_nodeClass) iferr_return;
	data.Set(maxon::nodes::NODESPACE::CREATEMATERIALGRAPHFUNC,
					 maxon::nodes::NODESPACE::CreateMaterialGraphFunc(CreateGraph)) iferr_return;
	data.Set(maxon::nodes::NODESPACE::CONFIGUREPREVIEWIMAGEREQUESTFUNC,
					 maxon::nodes::NODESPACE::ConfigurePreviewImageRequestFunc(ConfigurePreview)) iferr_return;
	maxon::BaseArray<maxon::Id> endIds;
	endIds.Append(kSurface) iferr_return;
	endIds.Append(kStandardSurface) iferr_return;
	data.Set(maxon::nodes::NODESPACE::MATERIALENDNODEIDS, endIds) iferr_return;
	maxon::BaseArray<maxon::Id> exchange;
	exchange.Append(maxon::NODESPACE::EXCHANGE::BUNDLE::VIEWPORTMATERIAL::GetId()) iferr_return;
	data.Set(maxon::nodes::NODESPACE::MATERIALEXCHANGEBUNDLEIDS, exchange) iferr_return;
	data.Set(maxon::nodes::NODESPACE::MATERIALEXCHANGECLASS, MaterialViewport::GetClass()) iferr_return;
	super.Init(data) iferr_return;
	return maxon::OK;
}
maxon::Result<void>
MaterialNodeSpace::CreateGraph(const maxon::nodes::NodesGraphModelRef& graph)
{
	iferr_scope;
	const auto templ = maxon::nodes::NodesLib::LoadTemplate(maxon::AssetInterface::GetBuiltinRepository(),
																													kSurface) iferr_return;
	graph.AddChild(maxon::Id("principled"), templ) iferr_return;
	return maxon::OK;
}
maxon::Result<void>
MaterialNodeSpace::ConfigurePreview(maxon::DataDictionaryObjectRef request)
{
	iferr_scope;
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER, MaterialSwatch::GetClass()) iferr_return;
	return maxon::OK;
}

MAXON_METHOD maxon::Result<void>
MaterialSwatch::Initialize(maxon::DataDictionaryObjectRef request, maxon::Int)
{
	// Graphs can temporarily lack values while editing or closing a document.
	// Keep preview jobs valid even then; render export reports unsupported inputs.
	iferr_scope_handler
	{
		_size = maxon::IntVector2d(64, 64);
		_color = maxon::Color32(0.8f);
		return maxon::OK;
	};
	_size = request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTURESIZE, maxon::IntVector2d(64, 64));
	if (_size.x <= 0 || _size.y <= 0 || _size.x > 2048 || _size.y > 2048)
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
	const maxon::GraphNode subject =
		request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT, maxon::GraphNode());
	if (subject.IsValid())
	{
		const auto port = subject.GetInputs().FindChild(maxon::Id("base_color")) iferr_return;
		if (port.IsValid())
		{
			const auto color = port.GetEffectivePortValue<maxon::Color>() iferr_return;
			if (color)
				_color = maxon::Color32(color.GetValueOrDefault());
		}
	}
	return maxon::OK;
}
MAXON_METHOD maxon::Result<void>
MaterialSwatch::ComputeIteration(const maxon::JobRef parent)
{
	iferr_scope;
	_pixels = NewObj(maxon::nodes::SamplesFloat32) iferr_return;
	_pixels->Resize(_size.x * _size.y) iferr_return;
	// Deliberately a base-color swatch, not a fabricated shaded sphere. Cycles
	// renders the actual material in Preview; asynchronous sphere previews follow.
	for (maxon::Int y = 0; y < _size.y; ++y)
	{
		if (parent.IsCancelled())
			return maxon::OK;
		for (maxon::Int x = 0; x < _size.x; ++x)
			(*_pixels)[y * _size.x + x] = maxon::nodes::SampleFloat32(_color.GetVector(), 1);
	}
	return maxon::OK;
}
MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput>
MaterialSwatch::TakeOutput()
{
	iferr_scope;
	maxon::nodes::PreviewImageProviderOutput output;
	output._iterationCount = 1;
	output._currentIterationIndex = 0;
	maxon::nodes::PreviewImageProviderOutputImage image;
	image._imageSize = _size;
	image._samplesFloat32Linear = _pixels;
	image._isFinal = true;
	output.SetResult(image) iferr_return;
	return output;
}

MAXON_METHOD maxon::Result<void>
MaterialViewport::Initialize(const maxon::Id&,
														 const maxon::Id& type,
														 const maxon::nodes::NodesGraphModelRef& graph,
														 const maxon::NodePath& end,
														 const maxon::NodePath&)
{
	_type = type;
	_graph = graph;
	_end = end;
	return maxon::OK;
}
MAXON_METHOD maxon::Result<maxon::DataDictionary>
MaterialViewport::GetMaterialParameters()
{
	// Official Maxon NodeSpaceViewportMaterialExample fallback. An unsupported
	// render graph must not propagate an error into Cinema's viewport exchange.
	iferr_scope_handler
	{
		return maxon::nodes::MaterialExchangeInterface::LoadMaterialDefaults(_type);
	};
	if (_end.IsEmpty())
		return maxon::nodes::MaterialExchangeInterface::LoadMaterialDefaults(_type);
	const auto v = ReadNode(_graph.GetNode(_end)) iferr_return;
	namespace View = maxon::NODESPACE::EXCHANGE::BUNDLE::VIEWPORTMATERIAL;
	maxon::DataDictionary p;
	if (v.metallic >= 0.5)
	{
		maxon::nodes::MaterialExchangeInterface::Insert(p, View::TYPE, View::TYPE_ENUM_METAL, true, 0)
			iferr_return;
	}
	else
	{
		maxon::nodes::MaterialExchangeInterface::Insert(p, View::TYPE, View::TYPE_ENUM_DIELECTRIC, true, 0)
			iferr_return;
	}
	maxon::nodes::MaterialExchangeInterface::Insert(
		p, View::BASE_COLOR, maxon::Color(v.color.x, v.color.y, v.color.z), true, 0) iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(p, View::BASE_COLOR_WEIGHT, 1.0 - v.metallic, true, 0)
		iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(p,
																									View::SPECULAR_COLOR,
																									maxon::Color(1.0 - v.metallic + v.color.x * v.metallic,
																															 1.0 - v.metallic + v.color.y * v.metallic,
																															 1.0 - v.metallic + v.color.z * v.metallic),
																									true,
																									0) iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(
		p, View::SPECULAR_COLOR_WEIGHT, (1.0 - v.metallic) * v.specular + v.metallic, true, 0) iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(p, View::SPECULAR_ROUGHNESS, v.roughness, true, 0)
		iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(p, View::SPECULAR_IOR, v.ior, true, 0) iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(
		p, View::EMISSION_COLOR, maxon::Color(v.emission.x, v.emission.y, v.emission.z), true, 0) iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(p, View::EMISSION_COLOR_WEIGHT, v.emissionStrength, true, 0)
		iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(p, View::TRANSMISSIVITY, v.transmission, true, 0)
		iferr_return;
	maxon::nodes::MaterialExchangeInterface::Insert(p, View::ALPHA, v.alpha, true, 0) iferr_return;
	return p;
}
MAXON_METHOD maxon::Result<void>
MaterialViewport::ConfigureTextureProviderRequest(maxon::DataDictionaryObjectRef)
{
	return maxon::OK; // All current viewport fields are constant; no baking request.
}

// Official example's lazy-description processor and registration lifecycle.
MAXON_COMPONENT_CLASS_REGISTER(MaterialNodeSystem, "org.cinecycles.class.nodesystem");
MAXON_COMPONENT_CLASS_REGISTER(MaterialSwatch, "org.cinecycles.class.materialswatch");
MAXON_COMPONENT_CLASS_REGISTER(MaterialViewport, "org.cinecycles.class.viewportmaterial");
MAXON_COMPONENT_OBJECT_REGISTER(MaterialNodeSpace, "org.cinecycles.nodespace");
MAXON_DECLARATION_REGISTER(maxon::DescriptionProcessors, "org.cinecycles.nodes.descriptionprocessor")
{
	return maxon::nodes::NodesLib::CreateNodeDescriptionProcessor(
		[](const maxon::Id& id,
			 const maxon::DataDescriptionDefinition&,
			 const maxon::DataDescription&) -> maxon::Result<maxon::nodes::NodeTemplate>
		{
			return maxon::nodes::NodesLib::CreateLazyTemplate(
				id,
				[id]() -> maxon::Result<maxon::nodes::NodeTemplate>
				{ return maxon::nodes::NodesLib::BuildNodeFromDescription(id, g_nodeClass); },
				g_nodeClass);
		});
}
static maxon::Result<void>
InitNodeSpace()
{
	iferr_scope_handler
	{
		g_spaceReady = false;
		g_spaceInitError = err.ToString();
		ApplicationOutput("Cinecycles node space initialization failed at @: @", g_spaceInitStep, err);
		return err;
	};
	g_spaceInitStep = "node system";
	g_nodeClass = MaterialNodeSystem::GetClass().Create() iferr_return;
	g_spaceInitStep = "resource directory";
	const auto resource = maxon::g_maxon.GetUrl().GetDirectory().Append("res"_s).Append("nodes"_s) iferr_return;
	g_spaceInitStep = "node description database";
	maxon::DataDescriptionDefinitionDatabaseInterface::RegisterDatabaseWithUrl(kDatabase, resource)
		iferr_return;
	g_databaseRegistered = true;
	g_spaceInitStep = "node space description";
	auto data = maxon::nodes::NodeSpaceHelpersInterface::LoadDescription(kSpace) iferr_return;
	g_spaceInitStep = "node space creation";
	auto space = MaterialNodeSpace::CreateInit(data) iferr_return;
	g_spaceInitStep = "node space registration";
	g_spaceRegistration = maxon::nodes::MaterialNodeSpaces::Register(kSpace, space) iferr_return;
	g_spaceReady = true;
	g_spaceInitStep = "ready";
	return maxon::OK;
}
static void
FreeNodeSpace()
{
	StopImagePathJobs();
	iferr_scope_handler
	{
		return;
	};
	g_spaceReady = false;
	g_spaceRegistration = maxon::GenericData();
	if (g_databaseRegistered)
	{
		maxon::DataDescriptionDefinitionDatabaseInterface::UnregisterDatabase(kDatabase) iferr_return;
		g_databaseRegistered = false;
	}
	g_nodeClass = nullptr;
}
MAXON_INITIALIZATION(InitNodeSpace, FreeNodeSpace);

Bool
RegisterMaterialCommands()
{
	return RegisterCommandPlugin(kCinecyclesMaterialCommandId,
															 "Cycles B"_s,
															 PLUGINFLAG_HIDEPLUGINMENU,
															 nullptr,
															 "Create Cycles B: Blender-style Principled material"_s,
															 NewObjClear(CreateMaterialCommand)) &&
		RegisterCommandPlugin(kCinecyclesStandardMaterialCommandId,
			"Cycles C"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cycles C: Cinema / Redshift-style node material"_s,
			NewObjClear(CreateMaterialCommand, true));
}
}
