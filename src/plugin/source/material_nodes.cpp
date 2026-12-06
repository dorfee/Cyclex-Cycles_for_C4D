// Native node integration adapted from Maxon example.nodes/source/space and
// command/create_node_material.cpp. Copyright MAXON Computer GmbH (2022).
// SDK example terms retained; new Cinecycles glue GPL-3.0-or-later.
// See licenses/PROVENANCE.md. No Redshift dependency or shader implementation.
#include "material_nodes.h"
#include "material_nodes_components.h"
#include "plugin_ids.h"
#include "mmaterial.h"
#include "c4d_shader.h"
#include "c4d_listview.h"
#include "customgui_bitmapbutton.h"
#include "lib_net.h"
#include "c4d_reflection.h"
#include "lib_layershader.h"
#include "xslafilter.h"
#include "xslacolorizer.h"
#include "xslafusion.h"
#include "xslagradient.h"
#include "xcolor.h"
#include "ocamera.h"
#include "onull.h"
#include "orscamera.h"
#include "tcompositing.h"
#include "customgui_gradient.h"
#include "feedback.h"
#include "light_source.h"
#include "tag_settings.h"
#include "object_settings.h"
#include "render_settings.h"
#include "xbitmap.h"
#include "c4d_thread.h"
#include "c4d_messagedata.h"
#include "build_version.h"
#include "scene_bridge.h"
#include <cstring>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include "maxon/iobrowse.h"
#include "maxon/datadescription_nodes.h"
#include "maxon/application.h"
#include "maxon/thread.h"
#include "maxon/assets.h"
#include "maxon/assetmanagerinterface.h"
#include "plugin_icons.h"
#include "maxon/category_asset.h"
#include "maxon/datadescription_string.h"
#include "maxon/datadescriptiondefinitiondatabase.h"
#include "maxon/datadescription_node_spaces.h"
#include "maxon/graph_helper.h"
#include "maxon/nodeslib.h"
#include "maxon/nodetemplate.h"
#include "maxon/derived_nodeattributes.h"
#include <chrono>
#include "maxon/datatype.h"
#include "maxon/dataserialize.h"
#include "maxon/material/materialexport.h"
#include "maxon/material/datadescription_material_standard_surface.h"
#include "maxon/material/datadescription_instructions.h"
#include "maxon/gfx_image.h"
#include "maxon/gfx_image_colorspaces.h"
#include "maxon/gfx_image_pixelformats.h"
#include "maxon/gfx_image_pixelhandler.h"
#include "maxon/gfx_image_colorprofile.h"
#include "maxon/datetime.h"
// Maxon headers (gradientmath/graph_helper) must precede <windows.h>; the SDK
// detect_win_macros check rejects a Maxon include after Windows macros.
#include "material_gradient.h"
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include "../../core/platform/win32_compat.h"
#endif
#include "../../shared/material_graph_wire.h"

namespace cinecycles
{
using namespace cinema;
#include "material_context_type.inc"
// Colour, vector or value outputs may be wired to a shader input (Material Output
// Surface). The token carries no data: capture turns the wire into an Emission closure.
static Bool ShaderConvertible(const maxon::DataType& src)
{
	return src==maxon::GetDataType<maxon::Color>() || src==maxon::GetDataType<maxon::Color32>() ||
		src==maxon::GetDataType<maxon::ColorA>() || src==maxon::GetDataType<maxon::ColorA32>() ||
		src==maxon::GetDataType<maxon::Vector>() || src==maxon::GetDataType<maxon::Float>() || src==maxon::GetDataType<maxon::Float32>();
}
maxon::Result<maxon::CONVERSION_FLAGS> MaterialNodeSystem::GetConversionFlags(const maxon::DataType& dest, const maxon::DataType& src) const
{
	if (dest==maxon::GetDataType<ShaderToken>() && ShaderConvertible(src)) return maxon::CONVERSION_FLAGS::WIDENING_LOSSY;
	return super.GetConversionFlags(dest, src);
}
maxon::Result<maxon::Data> MaterialNodeSystem::Convert(const maxon::DataType& dest, const maxon::ConstDataPtr& value) const
{
	iferr_scope;
	if (dest==maxon::GetDataType<ShaderToken>() && ShaderConvertible(value.GetType()))
	{
		maxon::Data token;
		token.Set(ShaderToken()) iferr_return;
		return token;
	}
	return super.Convert(dest, value);
}
namespace
{
const maxon::Id kSpace = maxon::Id("org.cinecycles.nodespace");
const maxon::Id kSurface = maxon::Id("org.cinecycles.node.principled");
const maxon::Id kStandardSurface = maxon::Id("org.cinecycles.node.standard_surface");
const maxon::Id kMaterialOutput = maxon::Id("org.cinecycles.node.material_output");
Bool IsCinecyclesSurface(const maxon::Id& asset)
{
	return asset == kSurface || asset == kStandardSurface;
}
// Explicit Output takes priority without changing legacy B/C graphs. Multiple
// outputs are an authoring error, never a traversal-order-dependent selection.
maxon::Result<maxon::GraphNode> ResolveCinecyclesEnd(NodeMaterial *owner,
 const maxon::nodes::NodesGraphModelRef& graph, Bool *rejected = nullptr)
{
 iferr_scope;
 maxon::GraphNode output;
 Bool ambiguous = false;
 maxon::GraphModelHelper::FindNodesByAssetId(graph, kMaterialOutput, true,
  [&](const maxon::GraphNode& node) -> Bool
  {
   if (output.IsValid()) { ambiguous = true; return false; }
   output = node; return true;
  }) iferr_return;
 if (ambiguous)
 {
  if (rejected) *rejected = true;
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Use exactly one Material Output per Cyclex material."_s);
 }
 if (output.IsValid()) return output;
 maxon::NodePath path;
 owner->GetMaterialNodePath(kSpace, path) iferr_return;
 if (path.IsEmpty())
 {
  if (rejected) *rejected = true;
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "No Cyclex surface end node."_s);
 }
 return graph.GetNode(path);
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
		return RejectMaterialInput(rejected, String("Missing Cyclex material port '") + String(id) +
			String("' on ") + String(node.GetId().ToString()) +
			String(". If the plugin was just updated, restart Cinema 4D (stale node description cache)."));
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
template<typename T> maxon::Result<T> OptionalValue(const maxon::GraphNode& node,const char *id,const T& fallback,Bool defaults,Bool *rejected)
{
 iferr_scope;
 const auto port=node.GetInputs().FindChild(maxon::Id(id)) iferr_return;
 if(!port.IsValid()) return fallback;
 return Value<T>(node,id,defaults,rejected);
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
 v.coat=OptionalValue<Float>(node,"coat",0,defaults,rejected) iferr_return;
 v.coatRoughness=OptionalValue<Float>(node,"coat_roughness",.03,defaults,rejected) iferr_return;
 v.coatIor=OptionalValue<Float>(node,"coat_ior",1.5,defaults,rejected) iferr_return;
 v.sheen=OptionalValue<Float>(node,"sheen",0,defaults,rejected) iferr_return;
 v.sheenRoughness=OptionalValue<Float>(node,"sheen_roughness",.5,defaults,rejected) iferr_return;
 const auto coat=OptionalValue<maxon::Color>(node,"coat_color",maxon::Color(1),defaults,rejected) iferr_return;
 const auto sheen=OptionalValue<maxon::Color>(node,"sheen_color",maxon::Color(1),defaults,rejected) iferr_return;
 v.coatColor=Vector(coat.r,coat.g,coat.b);v.sheenColor=Vector(sheen.r,sheen.g,sheen.b);
	return v;
}
// Blender-style default graph: <BSDF>.shader -> Material Output.surface. The output
// node is the end node (MATERIALENDNODEIDS lists kMaterialOutput first). No UV
// Context: an unconnected Context means the default UV set with identity mapping.
// The caller owns the graph transaction.
maxon::Result<void> PopulateBsdf(const maxon::nodes::NodesGraphModelRef& graph, const maxon::Id& asset, const maxon::Id& name)
{
	iferr_scope;
	const auto repository = maxon::AssetInterface::GetBuiltinRepository();
	const auto templ = maxon::nodes::NodesLib::LoadTemplate(repository, asset) iferr_return;
	const auto bsdf = graph.AddChild(name, templ) iferr_return;
	const auto outputTempl = maxon::nodes::NodesLib::LoadTemplate(repository, kMaterialOutput) iferr_return;
	const auto output = graph.AddChild(maxon::Id("material_output"), outputTempl) iferr_return;
	// Volume shaders (output "volume") feed Material Output Volume; BSDFs feed Surface.
	auto from = bsdf.GetOutputs().FindChild(maxon::Id("shader")) iferr_return;
	const Bool volume = !from.IsValid();
	if (volume) { from = bsdf.GetOutputs().FindChild(maxon::Id("volume")) iferr_return; }
	const auto to = output.GetInputs().FindChild(maxon::Id(volume ? "volume" : "surface")) iferr_return;
	if (!from.IsValid() || !to.IsValid())
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Cyclex BSDF/Material Output ports are missing."_s);
	from.Connect(to) iferr_return;
	return maxon::OK;
}
// Shared authoring setup. The NodeSpace callback already owns its write
// transaction; explicit commands open and commit their own transaction outside.
maxon::Result<void> PopulateSurface(const maxon::nodes::NodesGraphModelRef& graph, Bool standard)
{
	iferr_scope;
	// Native Add may be requested again for an existing graph. Preserve any
	// authored B/C surface; do not insert a second end node or rename the graph.
	Bool found = false;
	for (const auto& asset : { kMaterialOutput, kSurface, kStandardSurface })
	{
		maxon::GraphModelHelper::FindNodesByAssetId(graph, asset, true,
			[&](const maxon::GraphNode&) -> Bool { found = true; return false; }) iferr_return;
		if (found) return maxon::OK;
	}
	return PopulateBsdf(graph, standard ? kStandardSurface : kSurface, maxon::Id(standard ? "standard_surface" : "principled"));
}
maxon::Result<void> PopulateParticleMaterial(const maxon::nodes::NodesGraphModelRef& graph, Bool standard)
{
	iferr_scope;
	maxon::GraphNode surface;
	maxon::GraphModelHelper::FindNodesByAssetId(graph, standard ? kStandardSurface : kSurface, true,
		[&](const maxon::GraphNode& node) -> Bool { surface = node; return false; }) iferr_return;
	if (!surface.IsValid())
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Particle material has no surface."_s);
	for (const char *port : { "color", "alpha" })
	{
		const Bool color = String(port) == "color"_s;
		const maxon::Id asset(color ? "org.cinecycles.node.particle_color" : "org.cinecycles.node.particle_alpha");
		const auto templ = maxon::nodes::NodesLib::LoadTemplate(maxon::AssetInterface::GetBuiltinRepository(), asset) iferr_return;
		const auto node = graph.AddChild(maxon::Id(color ? "particle_color" : "particle_alpha"), templ) iferr_return;
		const auto output = node.GetOutputs().FindChild(maxon::Id(port)) iferr_return;
		const auto input = surface.GetInputs().FindChild(maxon::Id(color ? "base_color" : "alpha")) iferr_return;
		output.Connect(input) iferr_return;
	}
	return maxon::OK;
}
class CreateMaterialCommand final : public CommandData
{
	Bool _standard = false, _particles = false;
	const char *_preset = nullptr, *_presetName = nullptr; // BSDF asset + material name
public:
	explicit CreateMaterialCommand(Bool standard = false, Bool particles = false) : _standard(standard), _particles(particles) {}
	CreateMaterialCommand(const char *presetAsset, const char *presetName) : _standard(true), _preset(presetAsset), _presetName(presetName) {}
	Bool Execute(BaseDocument *doc, GeDialog *) override
	{
		const char *stage = "node space availability";
		iferr_scope_handler
		{
			GePrint(String("Cyclex material stage=") + String(stage) + String(": ") + String(err.ToString()));
			MessageDialog("Could not create Cyclex material. See the Console for details."_s);
			return false;
		};
		if (!doc || !GeIsMainThreadAndNoDrawThread())
			return false;
		if (!g_spaceReady)
		{
			GePrint(String("Cyclex node space initialization failed at ") + String(g_spaceInitStep) +
				String(": ") + String(g_spaceInitError));
			MessageDialog("Cyclex node space is unavailable. See the Console for the initialization error."_s);
			return false;
		}
		stage = "material allocation";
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
		stage = "graph creation";
		nodeMaterial->CreateEmptyGraph(kSpace) iferr_return;
		const auto& graph = nodeMaterial->GetGraph(kSpace) iferr_return;
		{
			auto transaction = graph.BeginTransaction() iferr_return;
			stage = "surface instantiation";
			if (_preset)
			{
				const maxon::Id asset(_preset);
				static constexpr char prefix[] = "org.cinecycles.node.";
				PopulateBsdf(graph, asset, maxon::Id(_preset + sizeof(prefix) - 1)) iferr_return; // node id "glass" etc.
			}
			else { PopulateSurface(graph, _standard) iferr_return; }
			if (_particles)
			{
				stage = "particle attributes";
				PopulateParticleMaterial(graph, _standard) iferr_return;
			}
			transaction.Commit() iferr_return;
		}
		stage = "surface end node";
		maxon::NodePath end;
		nodeMaterial->GetMaterialNodePath(kSpace, end) iferr_return;
		if (end.IsEmpty())
		{
			const maxon::Result<void> validation = maxon::IllegalStateError(MAXON_SOURCE_LOCATION,
				"Created graph has no Cyclex surface end node."_s);
			validation iferr_return;
		}
		material->SetName(_preset ? String(_presetName) : (_particles ? "Cyclex Particle Material"_s : (_standard ? "Cyclex"_s : "Principled BSDF"_s)));
		stage = "document insertion";
		StopAllThreads(); // Explicit command only; never from the native Add graph callback.
		{
			if (!doc->StartUndo())
			{
				const maxon::Result<void> failed = maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Cannot start material Undo group."_s);
				failed iferr_return;
			}
			finally { doc->EndUndo(); };
			doc->InsertMaterial(material);
			if (!doc->AddUndo(UNDOTYPE::NEWOBJ, material))
			{
				material->Remove(); // Detached material remains owned by the outer finally.
				const maxon::Result<void> failed = maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
				failed iferr_return;
			}
			inserted = true;
			doc->SetActiveMaterial(material);
		}
		material->Message(MSG_UPDATE);
		material->Update(false, true);
		EventAdd();
		return true;
	}
};
}

String
DescribeMaterialSource(BaseMaterial *material)
{
	iferr_scope_handler
	{
		return String("material metadata unavailable: ") + String(err.ToString());
	};
	if (!material) return "default material"_s;
	String result = String("type=") + String::IntToString(material->GetType()) +
		String(" nodeBased=") + String::IntToString(material->IsNodeBased() ? 1 : 0) + String(" spaces=[");
	const auto spaces = material->GetAllNimbusRefs() iferr_return;
	Bool first = true;
	for (const auto& entry : spaces)
	{
		if (!first) result += String(", ");
		result += String(entry.GetKey().ToString());
		first = false;
	}
	result += String("]");
	if (BaseShader *shader = material->GetFirstShader())
		result += String(" firstShaderType=") + String::IntToString(shader->GetType()) +
			String(" firstShader='") + shader->GetName() + String("'");
	return result;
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
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "No Cyclex surface end node."_s);
	const maxon::GraphNode node = graph.GetNode(end);
	const auto asset = node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
	if (!IsCinecyclesSurface(asset.Get<0>()))
		return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION, "Unsupported Cyclex surface node."_s);
	if (!graphDefaults)
	{
		MaterialGraphData authored;
		ReadCinecyclesGraph(material, material->GetDocument(), authored, error) iferr_return;
		// Only a single-node graph is accepted below, so only node 0 can be a new
		// (Extended/BSDF/texture) node; read it with an explicit size check.
		const Int size=authored.structure.GetCount();
		const Bool header=size>=Int(delta::material::kHeader);
		const UInt32 count=header?delta::R32(authored.structure.GetFirst()+4):0;
		const Bool extended=count==1 && size>=Int(delta::material::kHeader+delta::material::kNode) &&
			delta::material::IsNewNode(delta::R32(authored.structure.GetFirst()+delta::material::kHeader+4));
        if (extended || authored.pendingImages || !header || count > 1)
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,
				"Shader graphs are available in incremental Cyclex IPR. The legacy offline snapshot does not carry shader graphs yet."_s);
		values = authored.uniform;
		return true;
	}
	values = ReadNode(node, graphDefaults) iferr_return;
	return true;
}

#include "material_image_paths.inc"
maxon::Result<Bool> ResolveLightResource(const String& source,BaseDocument *document,maxon::BaseArray<MaterialImagePath>& paths,String& local,Bool& rejected)
{
 iferr_scope_handler
 {
  if(err.IsInstanceOf<maxon::IoError>() ||
      (err.IsInstanceOf<maxon::IllegalArgumentError>() && !err.IsInstanceOf<maxon::NullptrError>()))rejected=true;
  return err;
 };
 Int32 position=0;
 if(source.FindFirst("://"_s,&position))
 {
  const auto url=maxon::Url(source);
  return ResolveImagePath(url,document,&paths,local,&rejected);
 }
 const auto url=cinema::MaxonConvert(Filename(source),MAXONCONVERTMODE::NONE);
 return ResolveImagePath(url,document,&paths,local,&rejected);
}
static UInt64 NativeShaderStamp(BaseShader *shader,UInt32 depth=0)
{
 if(depth>=256)return 0;
 UInt64 h=14695981039346656037ull;
 for(;shader;shader=shader->GetNext())
 {
  h=(h^UInt64(reinterpret_cast<UInt>(shader)))*1099511628211ull;
  h=(h^UInt64(shader->GetDirty(DIRTYFLAGS::DATA)))*1099511628211ull;
  h=(h^NativeShaderStamp(shader->GetDown(),depth+1))*1099511628211ull;
 }
 return h;
}
// Object link ports (Uuid data, net.maxon.ui.baselink GUI) hold the object's creator
// marker. Accept both the GeMarker bytes and the MAXON_CREATOR_ID unique ID.
static Bool ObjectHasUuid(const BaseObject* object,const UChar (&bytes)[16])
{
 void* marker=nullptr;Int32 size=0;
 object->GetMarker().GetMemory(marker,size);
 if(marker && size==16 && memcmp(marker,bytes,16)==0)return true;
 const Char* creator=nullptr;Int length=0;
 return object->FindUniqueID(MAXON_CREATOR_ID,creator,length) && creator && length==16 && memcmp(creator,bytes,16)==0;
}
static maxon::Result<maxon::Uuid> ObjectUuid(const BaseObject* object)
{
 iferr_scope;
 const Char* creator=nullptr;Int length=0;
 if(object->FindUniqueID(MAXON_CREATOR_ID,creator,length) && creator && length==16)
  return maxon::Uuid(reinterpret_cast<const UChar*>(creator),16);
 void* marker=nullptr;Int32 size=0;
 object->GetMarker().GetMemory(marker,size);
 if(!marker || size!=16)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Object has no unique marker."_s);
 return maxon::Uuid(static_cast<const UChar*>(marker),16);
}
// The document object a link port points to, or nullptr (empty link, deleted object).
static maxon::Result<BaseObject*> FindObjectByUuid(BaseDocument* document,const maxon::Uuid& link)
{
 iferr_scope;
 if(!document || link.IsEmpty())return nullptr;
 UChar bytes[16];
 link.Get(bytes,16) iferr_return;
 maxon::BaseArray<BaseObject*> pending;
 if(document->GetFirstObject()){pending.Append(document->GetFirstObject()) iferr_return;}
 while(pending.GetCount())
 {
  BaseObject* object=nullptr;pending.Pop(&object);
  if(ObjectHasUuid(object,bytes))return object;
  if(object->GetNext()){pending.Append(object->GetNext()) iferr_return;}
  if(object->GetDown()){pending.Append(object->GetDown()) iferr_return;}
 }
 return nullptr;
}
maxon::Result<Bool> ReadCinecyclesGraphStamp(BaseMaterial *material,UInt64& stamp)
{
 iferr_scope;
 stamp=0;
 if(!GeIsMainThreadAndNoDrawThread())return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Material stamps require non-draw main context."_s);
 if(!material)return false;
 stamp=NativeShaderStamp(material->GetFirstShader());
 const auto spaces=material->GetAllNimbusRefs() iferr_return;
 for(const auto& entry:spaces)
 {
  const auto graph=static_cast<NodeMaterial*>(material)->GetGraph(entry.GetKey()) iferr_return;
  stamp=(stamp^UInt64(entry.GetKey().ToString().GetHashCode()))*1099511628211ull;
  stamp=(stamp^UInt64(graph.GetModificationStamp()))*1099511628211ull;
  // A Reference Object can move without changing its material graph. Include the
  // resolved transforms (also missing/duplicate-name changes) in the material stamp.
  maxon::GraphModelHelper::FindNodesByAssetId(graph,maxon::Id("org.cinecycles.node.triplanar"),true,
   [&](const maxon::GraphNode& node)->maxon::Result<Bool>
   {
    iferr_scope;
    const auto objectId=maxon::InternedId::Create("object") iferr_return;
    const auto space=OptionalValue<maxon::InternedId>(node,"projection_space",objectId,false,nullptr) iferr_return;
    const auto mode=OptionalValue<maxon::InternedId>(node,"reference_mode",objectId,false,nullptr) iferr_return;
    if(space!=maxon::Id("reference") || mode!=maxon::Id("object"))return true;
    const auto link=OptionalValue<maxon::Uuid>(node,"reference_link",maxon::Uuid(),false,nullptr) iferr_return;
    BaseObject* object=FindObjectByUuid(material->GetDocument(),link) iferr_return;
    UChar bytes[48]{};
    if(object)
    {
     const Matrix matrix=object->GetMg();
     const Vector vectors[]={matrix.sqmat.v1,matrix.sqmat.v2,matrix.sqmat.v3,matrix.off};
     for(Int i=0;i<4;++i){delta::WF(bytes+i*12,Float32(vectors[i].x));delta::WF(bytes+i*12+4,Float32(vectors[i].y));delta::WF(bytes+i*12+8,Float32(vectors[i].z));}
    }
    stamp=delta::Hash(bytes,48,stamp); // Also changes when the linked object is deleted.
    return true;
   }) iferr_return;

 }
 return true;
}

#include "material_image_export.inc"
#include "material_node_authoring.inc"

MAXON_METHOD maxon::Result<void>
MaterialNodeSpace::Init(maxon::DataDictionary data)
{
	iferr_scope;
	data.Set(maxon::nodes::NODESPACE::SPACEID, kSpace) iferr_return;
	data.Set(maxon::nodes::NODESPACE::SPACENAME, "Cyclex"_s) iferr_return;
	maxon::BaseArray<maxon::Int> renderers;
	renderers.Append(kCinecyclesRendererId) iferr_return;
	data.Set(maxon::nodes::NODESPACE::RENDERERS, renderers) iferr_return;
	data.Set(maxon::nodes::NODESPACE::NODESYSTEMCLASS, g_nodeClass) iferr_return;
	data.Set(maxon::nodes::NODESPACE::CREATEMATERIALGRAPHFUNC,
					 maxon::nodes::NODESPACE::CreateMaterialGraphFunc(CreateGraph)) iferr_return;
	data.Set(maxon::nodes::NODESPACE::CONFIGUREPREVIEWIMAGEREQUESTFUNC,
					 maxon::nodes::NODESPACE::ConfigurePreviewImageRequestFunc(ConfigurePreview)) iferr_return;
	maxon::BaseArray<maxon::Id> endIds;
	endIds.Append(kMaterialOutput) iferr_return; // SDK: first ID has priority.
	endIds.Append(kSurface) iferr_return;
	endIds.Append(kStandardSurface) iferr_return;
	data.Set(maxon::nodes::NODESPACE::MATERIALENDNODEIDS, endIds) iferr_return;
	maxon::BaseArray<maxon::Id> exchange;
	exchange.Append(maxon::NODESPACE::EXCHANGE::BUNDLE::VIEWPORTMATERIAL::GetId()) iferr_return;
	data.Set(maxon::nodes::NODESPACE::MATERIALEXCHANGEBUNDLEIDS, exchange) iferr_return;
	data.Set(maxon::nodes::NODESPACE::MATERIALEXCHANGECLASS, MaterialViewport::GetClass()) iferr_return;
    // SDK2026.3 node_spaces.h: native drop on canvas and compatible ports.
    // Keep the existing asset/port IDs so saved Image Texture graphs survive.
    data.Set(maxon::nodes::NODESPACE::IMAGENODEASSETID, maxon::Id("org.cinecycles.node.image")) iferr_return;
    maxon::nodes::NODESPACE::ImageNodePortTuple imagePorts;
    const auto color=maxon::InternedId::Create("color") iferr_return;
    const auto filename=maxon::InternedId::Create("filename") iferr_return;
    const auto start=maxon::InternedId::Create("sequence_start") iferr_return;
    const auto end=maxon::InternedId::Create("sequence_end") iferr_return;
    imagePorts.first = maxon::NodePath::Create(maxon::ToSingletonBlock(color)) iferr_return;
    imagePorts.second = maxon::NodePath::Create(maxon::ToSingletonBlock(filename)) iferr_return;
    imagePorts.third = maxon::NodePath::Create(maxon::ToSingletonBlock(start)) iferr_return;
    imagePorts.fourth = maxon::NodePath::Create(maxon::ToSingletonBlock(end)) iferr_return;
    data.Set(maxon::nodes::NODESPACE::IMAGENODEPORTS, imagePorts) iferr_return;
	super.Init(data) iferr_return;
	return maxon::OK;
}
maxon::Result<void>
MaterialNodeSpace::CreateGraph(const maxon::nodes::NodesGraphModelRef& graph)
{
	iferr_scope_handler
	{
		ApplicationOutput("Cyclex native Add: default Cyclex graph creation failed: @", err);
		return err;
	};
	// Native Add owns notification/commit of the selected material. Sending
	// MSG_UPDATE from inside its graph write lock would risk reentrant evaluation.
	PopulateSurface(graph, true) iferr_return;
	return maxon::OK;
}
// Native description finalization sets only new Ramp instances, never saved graph values.
// Maxon example.nodes nodespace_impl.cpp uses the same hook for variadic defaults.
static maxon::Result<void> SeedRampKnots(const maxon::nodes::MutableRoot& root)
{
  iferr_scope;
  const auto bundle=root.GetInputs().FindPort(maxon::Id("gradient")) iferr_return;
  maxon::InternedId linear;
  linear.Init(maxon::Id("linearknot")) iferr_return; // == ramp::ids::LINEAR
  for(Int i=0;i<2;++i) {
   const auto knot=bundle.FindPort(maxon::Id(i?"_1":"_0")) iferr_return;
   if(!knot)continue;
   knot.FindPort(maxon::Id("color")).SetPortValue(maxon::ColorA(i?1.0:0.0,i?1.0:0.0,i?1.0:0.0,1.0)) iferr_return;
   knot.FindPort(maxon::Id("position")).SetPortValue(maxon::Float(i)) iferr_return;
   knot.FindPort(maxon::Id("interpolation")).SetPortValue(linear) iferr_return;
  }
  return maxon::OK;
}
MAXON_DECLARATION_REGISTER(maxon::nodes::DescriptionFinalizers, )
{
 objectId=maxon::Id("org.cinecycles.node.color_ramp");
 return maxon::nodes::DescriptionFinalizers::EntryType(&SeedRampKnots);
}
MAXON_DECLARATION_REGISTER(maxon::nodes::DescriptionFinalizers, )
{
 objectId=maxon::Id("org.cinecycles.node.ramp");
 return maxon::nodes::DescriptionFinalizers::EntryType(&SeedRampKnots);
}
#include "material_gradient_preview.inc"
// N7: texture/color node previews use the viewport CPU evaluator (material_viewport.inc).
maxon::Result<Bool> ConfigureNodeTexturePreview(maxon::DataDictionaryObjectRef request,const maxon::GraphNode& subject);
maxon::Result<Bool> ShaderBallSubject(const maxon::GraphNode& subject);

// Diagnostic for node previews that never reach the texture route: record what Cinema
// actually sends (intent, subject kind/path/asset, size, texture ids, graph contents).
static void LogPreviewRequest(const maxon::DataDictionaryObjectRef& request,const maxon::GraphNode& subject,const maxon::InternedId& intent)
{
	iferr_scope_handler {return;};
	// Material thumbnails (graph root) are frequent and identical: record the first one only.
	static maxon::AtomicBool rootLogged;
	if(subject.IsValid() && subject.GetPath().IsEmpty() && rootLogged.Swap(true)) return;
	String text=String("intent=")+String(intent.ToString());
	const auto size=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTURESIZE,maxon::IntVector2d());
	text+=String(" size=")+String::IntToString(size.x)+String("x")+String::IntToString(size.y);
	text+=String(" textureids=")+String::IntToString(request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTUREIDS,maxon::Array<maxon::Id>()).GetCount());
	text+=String(" progression=")+String::IntToString(request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::PROGRESSIONTHRESHOLD,maxon::Int(-1)));
	if(!subject.IsValid()) text+=String(" subject=invalid");
	else
	{
		text+=String(" kind=")+String::IntToString(Int64(subject.GetKind()))+String(" path=")+String(subject.GetPath().ToString());
		maxon::GraphNode owner=subject;
		if(owner.GetKind()!=maxon::NODE_KIND::NODE){owner=subject.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;}
		if(owner.IsValid())
		{
			const auto value=owner.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
			text+=String(" asset=")+String(value.Get<0>().ToString());
		}
		maxon::GraphModelRef graph=subject.GetGraph();
		const maxon::GraphNode root=graph.GetViewRoot();
		Int count=0;String children;
		root.GetChildren([&](const maxon::GraphNode& child)->maxon::Result<Bool>
		{
			iferr_scope;
			if(++count>12) return false;
			const auto v=child.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
			children+=String(" ")+String(child.GetPath().ToString())+String("=")+String(v.Get<0>().ToString());
			return true;
		},maxon::NODE_KIND::NODE) iferr_return;
		text+=String(" graph_nodes:")+children;
	}
	String keys=request.ToString();
	if(keys.GetLength()>1500) keys=keys.SubStr(0,1500)+String("...");
	text+=String(" request=")+keys;
	FeedbackDeferred(FeedbackLevel::Info,"preview.request"_s,text);
}

maxon::Result<void>
MaterialNodeSpace::ConfigurePreview(maxon::DataDictionaryObjectRef request)
{
	iferr_scope;
    const auto intent=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::INTENT,maxon::nodes::PREVIEWIMAGEREQUEST::INTENT_NODE2D);
    LogPreviewRequest(request,request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,maxon::GraphNode()),intent);
    if(intent==maxon::nodes::PREVIEWIMAGEREQUEST::INTENT_GRADIENTAVERAGE || intent==maxon::nodes::PREVIEWIMAGEREQUEST::INTENT_GRADIENTBAR) {
        request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER,GradientPreview::GetClass()) iferr_return;
        return maxon::OK;
    }
    if(intent==maxon::nodes::PREVIEWIMAGEREQUEST::INTENT_NODE2D &&
        !request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,maxon::GraphNode()).IsValid()) {
        // Node Editor/AM node previews arrive with NODE_ASSET_ID only; SUBJECT comes at Initialize.
        const maxon::Id asset=request.Get(maxon::Id("NODE_ASSET_ID"),maxon::Id());
        namespace m=delta::material;
        const UInt32 type=GraphCapture::NodeType(asset);
        const Bool texture=type==m::ImageTexture || type==m::GradientTexture || type==m::ColorRamp ||
            type==m::MixColor || type==m::ColorAdjust || type==m::MaskMultiply || type==m::RgbToBw ||
            type==m::RgbSplit || type==m::NormalMap || type==m::Bump || m::IsProceduralTexture(type) || type==m::ScalarMath || type==m::VectorMath;
        Bool ball=asset==kMaterialOutput || IsCinecyclesSurface(asset);
        for(const Char* id:{"org.cinecycles.node.glass","org.cinecycles.node.metallic","org.cinecycles.node.toon",
            "org.cinecycles.node.translucent","org.cinecycles.node.transparent","org.cinecycles.node.mix_shader"})
            if(asset==maxon::Id(id)) ball=true;
        if(texture) {request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER,NodeTexturePreview::GetClass()) iferr_return;}
        else if(ball) {request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER,ShaderBallPreview::GetClass()) iferr_return;}
        else {request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER,MaterialSwatch::GetClass()) iferr_return;}
        return maxon::OK;
    }
    if(intent==maxon::nodes::PREVIEWIMAGEREQUEST::INTENT_NODE2D) {
        // Any failure keeps the flat swatch; a preview never blocks graph editing.
        iferr(const Bool texture=ConfigureNodeTexturePreview(request,request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,maxon::GraphNode())))
        {FeedbackDeferred(FeedbackLevel::Info,"preview.node"_s,String("Node preview setup failed, flat swatch: ")+String(err.ToString()));}
        else if(texture) return maxon::OK;
        const auto subject=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,maxon::GraphNode());
        Bool ball=false;
        iferr(ball=ShaderBallSubject(subject)) {ball=false;}
        if(ball) {
            request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER,ShaderBallPreview::GetClass()) iferr_return;
            return maxon::OK;
        }
    }
    else FeedbackDeferred(FeedbackLevel::Info,"preview.node.intent"_s,String("Preview request with intent ")+String(intent.ToString())+String(" uses the flat swatch."));
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER, MaterialSwatch::GetClass()) iferr_return;
	return maxon::OK;
}

// Surface source that should preview as a flat square: the node feeding Material Output
// Surface when it is a texture/colour node (not a shader). Subject may be the Material
// Output node or the graph root (Material Manager). Invalid node = keep the ball.
static maxon::Result<maxon::GraphNode> SquareSurfaceSource(const maxon::GraphNode& subject)
{
	iferr_scope;
	if(!subject.IsValid()) return maxon::GraphNode();
	maxon::GraphNode output=subject;
	if(output.GetKind()!=maxon::NODE_KIND::NODE) { output=subject.GetAncestor(maxon::NODE_KIND::NODE) iferr_return; }
	if(!output.IsValid()) return maxon::GraphNode();
	auto asset=output.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
	if(asset.Get<0>().IsEmpty())
	{
		// Graph root: the material's single Material Output, if any.
		maxon::GraphNode found;
		const auto graph=maxon::Cast<maxon::nodes::NodesGraphModelRef>(output.GetGraph());
		if(graph==nullptr) return maxon::GraphNode();
		maxon::GraphModelHelper::FindNodesByAssetId(graph,kMaterialOutput,true,[&](const maxon::GraphNode& node)->Bool{found=node;return false;}) iferr_return;
		if(!found.IsValid()) return maxon::GraphNode();
		output=found;
	}
	else if(asset.Get<0>()!=kMaterialOutput) return maxon::GraphNode();
	const auto input=output.GetInputs().FindChild(maxon::Id("surface")) iferr_return;
	if(!input.IsValid()) return maxon::GraphNode();
	const auto port=ImageSource(input,nullptr) iferr_return;
	if(!port.IsValid()) return maxon::GraphNode();
	const auto node=port.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
	if(!node.IsValid()) return maxon::GraphNode();
	const auto source=node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
	namespace m=delta::material;
	const UInt32 type=GraphCapture::NodeType(source.Get<0>());
	const Bool texture=type==m::ImageTexture || type==m::GradientTexture || type==m::ColorRamp || type==m::MixColor ||
		type==m::ColorAdjust || type==m::MaskMultiply || m::IsProceduralTexture(type);
	return texture?node:maxon::GraphNode();
}
// N9: which preview subjects render the shader ball (whole material) instead of a swatch.
maxon::Result<Bool> ShaderBallSubject(const maxon::GraphNode& subject)
{
	iferr_scope;
	if(!subject.IsValid()) return false;
	maxon::GraphNode node=subject;
	if(node.GetKind()!=maxon::NODE_KIND::NODE) { node=subject.GetAncestor(maxon::NODE_KIND::NODE) iferr_return; }
	if(!node.IsValid()) return false;
	const auto value=node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
	const maxon::Id asset=value.Get<0>();
	if(asset.IsEmpty()) return true; // graph root: the material itself
	if(asset==kMaterialOutput || IsCinecyclesSurface(asset)) return true;
	for(const Char* id:{"org.cinecycles.node.glass","org.cinecycles.node.metallic","org.cinecycles.node.toon",
		"org.cinecycles.node.translucent","org.cinecycles.node.transparent","org.cinecycles.node.mix_shader"})
		if(asset==maxon::Id(id)) return true;
	return false;
}
static maxon::Result<maxon::Color32> SwatchColor(const maxon::GraphNode& subject)
{
	iferr_scope;
	maxon::Color32 result(0.8f);
	maxon::GraphNode node = subject;
	if (node.IsValid() && node.GetKind() != maxon::NODE_KIND::NODE)
	{ node = subject.GetAncestor(maxon::NODE_KIND::NODE) iferr_return; }
	if (node.IsValid())
	{
		const auto surface = node.GetInputs().FindChild(maxon::Id("surface")) iferr_return;
		const auto source = ImageSource(surface, nullptr) iferr_return;
		if (source.IsValid()) { node = source.GetAncestor(maxon::NODE_KIND::NODE) iferr_return; }
	}
	if (node.IsValid())
	{
		auto port = node.GetInputs().FindChild(maxon::Id("base_color")) iferr_return;
		if (!port.IsValid()) { port = node.GetInputs().FindChild(maxon::Id("color")) iferr_return; }
		if (port.IsValid())
		{
			const auto color = port.GetEffectivePortValue<maxon::Color>() iferr_return;
			if (color) result = maxon::Color32(color.GetValueOrDefault());
		}
	}
	return result;
}

// N10 tier 0 (material_ball_quick.inc, after the viewport exchange it reuses).
maxon::Result<void> QuickBallSetup(QuickBall& q,const maxon::nodes::NodesGraphModelRef& graph,Bool bake);
maxon::Result<Bool> QuickBallRender(QuickBall& q,const maxon::JobRef& parent,const maxon::IntVector2d& size,maxon::nodes::SamplesFloat32Ref& out);
// Quick passes still waiting to render; full renders yield to them (all thumbnails first).
static maxon::AtomicInt32 g_ballQuickPending;
// N11: the persistent session (worker_bridge.cpp) calls this on the main thread.
// The clone of a BSDF-node preview gets that node wired to Material Output Surface, so
// the ball shows the node itself, not the whole material (e.g. an input of Mix Shader).
static maxon::Result<void> RewireBallSurface(BaseMaterial* clone,const maxon::NodePath& solo)
{
	iferr_scope;
	auto* owner=static_cast<NodeMaterial*>(clone);
	if(!owner->HasSpace(kSpace)) return maxon::OK;
	const maxon::nodes::NodesGraphModelRef graph=owner->GetGraph(kSpace) iferr_return;
	const maxon::GraphNode node=graph.GetNode(solo);
	maxon::GraphNode output;
	maxon::GraphModelHelper::FindNodesByAssetId(graph,kMaterialOutput,true,[&](const maxon::GraphNode& found)->Bool{output=found;return false;}) iferr_return;
	if(!node.IsValid() || !output.IsValid()) return maxon::OK;
	const auto from=node.GetOutputs().FindChild(maxon::Id("shader")) iferr_return;
	const auto surface=output.GetInputs().FindChild(maxon::Id("surface")) iferr_return;
	if(!from.IsValid() || !surface.IsValid()) return maxon::OK;
	auto transaction=graph.BeginTransaction() iferr_return;
	surface.RemoveConnections(maxon::PORT_DIR::INPUT) iferr_return;
	from.Connect(surface) iferr_return;
	transaction.Commit() iferr_return;
	return maxon::OK;
}
BaseMaterial* ShaderBallTask::CloneMaterial()
{
	BaseMaterial* material=NodeMaterial::GetMaterial(graph);
	BaseMaterial* clone=material?static_cast<BaseMaterial*>(material->GetClone(COPYFLAGS::NONE,nullptr)):nullptr;
	if(clone && !solo.IsEmpty())
	{
		iferr(RewireBallSurface(clone,solo))
		{FeedbackDeferred(FeedbackLevel::Info,"preview.material"_s,String("Node ball shows the whole material, rewiring failed: ")+String(err.ToString()));}
	}
	return clone;
}
const BaseDocument* ShaderBallTask::Document()
{
	BaseMaterial* material=NodeMaterial::GetMaterial(graph);
	return material?material->GetDocument():nullptr;
}
// Ball of a BSDF node: its path when it is not what Material Output Surface already
// renders (then the material ball is shared); empty for Output, graph root and fallbacks.
static maxon::Result<maxon::NodePath> BallSoloPath(const maxon::GraphNode& subject)
{
	iferr_scope;
	if(!subject.IsValid()) return maxon::NodePath();
	maxon::GraphNode node=subject;
	if(node.GetKind()!=maxon::NODE_KIND::NODE) { node=subject.GetAncestor(maxon::NODE_KIND::NODE) iferr_return; }
	if(!node.IsValid()) return maxon::NodePath();
	const auto asset=node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
	if(asset.Get<0>().IsEmpty() || asset.Get<0>()==kMaterialOutput) return maxon::NodePath();
	const auto shader=node.GetOutputs().FindChild(maxon::Id("shader")) iferr_return;
	if(!shader.IsValid()) return maxon::NodePath();
	const auto graph=maxon::Cast<maxon::nodes::NodesGraphModelRef>(node.GetGraph());
	if(graph==nullptr) return maxon::NodePath();
	maxon::GraphNode output;
	maxon::GraphModelHelper::FindNodesByAssetId(graph,kMaterialOutput,true,[&](const maxon::GraphNode& found)->Bool{output=found;return false;}) iferr_return;
	if(!output.IsValid()) return maxon::NodePath();
	const auto surface=output.GetInputs().FindChild(maxon::Id("surface")) iferr_return;
	if(surface.IsValid())
	{
		const auto port=ImageSource(surface,nullptr) iferr_return;
		if(port.IsValid())
		{
			const auto source=port.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
			if(source.IsValid() && source.GetPath()==node.GetPath()) return maxon::NodePath();
		}
	}
	return node.GetPath();
}
// Cycles ball cache (session memory). Key: graph identity + requested size; the graph
// modification stamp decides freshness. Material Manager shows the CPU ball as its final
// image, then this cache answers the re-request triggered after the Cycles render.
struct BallCacheEntry
{
	maxon::nodes::NodesGraphModelRef graph;
	maxon::NodePath solo; // BSDF node ball (empty: the material)
	maxon::IntVector2d size;
	UInt stamp=0;
	maxon::nodes::SamplesFloat32Ref pixels; // top-down, unflipped
	Float64 refreshedAt=0;
	Bool heavy=false;   // heavy lane: last ball >400 ms, or converter hint (>=16 MB of textures)
	Bool learned=false; // heavy comes from a measured render
	maxon::StrongRef<ShaderBallTask> pending;
};
static maxon::Spinlock g_ballCacheLock;
static maxon::BaseArray<BallCacheEntry>* g_ballCache=nullptr;
static BallCacheEntry* FindBallEntry(const maxon::nodes::NodesGraphModelRef& graph,const maxon::NodePath& solo,const maxon::IntVector2d& size,Bool create)
{
	iferr_scope_handler {return nullptr;};
	if(!g_ballCache){if(!create) return nullptr;g_ballCache=NewObj(maxon::BaseArray<BallCacheEntry>) iferr_return;}
	for(auto& e:*g_ballCache) if(e.size==size && e.graph==graph && e.solo==solo) return &e;
	if(!create) return nullptr;
	// Capacity well above a scene's material count (256 caused endless re-render churn with
	// 263 materials): evict the oldest finished entry, never one that is still pending.
	if(g_ballCache->GetCount()>=4096)
	{
		Int victim=0;
		while(victim<g_ballCache->GetCount() && (*g_ballCache)[victim].pending && !(*g_ballCache)[victim].pending->done.Load()) ++victim;
		if(victim<g_ballCache->GetCount()) {g_ballCache->Erase(victim) iferr_return;}
	}
	auto& e=g_ballCache->Append() iferr_return;
	e.graph=graph;e.solo=solo;e.size=size;
	return &e;
}
// Fresh cached Cycles ball, or nullptr. Right after a refresh the stamp may have moved
// (Update), so the newest image is accepted for a short grace period: no refresh loop.
// Newest finished ball of this material at this size, whatever its stamp (fallback only).
static maxon::nodes::SamplesFloat32Ref LatestBall(const maxon::nodes::NodesGraphModelRef& graph,const maxon::NodePath& solo,const maxon::IntVector2d& size)
{
	maxon::ScopedLock lock(g_ballCacheLock);
	BallCacheEntry* e=FindBallEntry(graph,solo,size,false);
	return e?e->pixels:maxon::nodes::SamplesFloat32Ref();
}
static maxon::nodes::SamplesFloat32Ref CachedBall(const maxon::nodes::NodesGraphModelRef& graph,const maxon::NodePath& solo,const maxon::IntVector2d& size,UInt stamp)
{
	maxon::ScopedLock lock(g_ballCacheLock);
	BallCacheEntry* e=FindBallEntry(graph,solo,size,false);
	if(!e || !e->pixels) return maxon::nodes::SamplesFloat32Ref();
	if(e->stamp>=stamp) return e->pixels; // same or newer state
	if(GeGetMilliSeconds()-e->refreshedAt<3000){e->stamp=stamp;return e->pixels;} // adopt the post-refresh stamp
	return maxon::nodes::SamplesFloat32Ref();
}
// Background submit: one live task per graph/size/stamp; nothing when already cached.
static maxon::AtomicInt64 g_ballPrefetched,g_ballAdopted,g_ballOwn;
static Bool SubmitBackgroundBall(const maxon::nodes::NodesGraphModelRef& graph,const maxon::NodePath& solo,const maxon::IntVector2d& size,UInt stamp,Bool refresh,Bool hintHeavy=false,Bool urgent=false)
{
	iferr_scope_handler {return false;};
	maxon::StrongRef<ShaderBallTask> task;
	{
		maxon::ScopedLock lock(g_ballCacheLock);
		BallCacheEntry* e=FindBallEntry(graph,solo,size,true);
		if(!e) return false;
		if(e->pixels && e->stamp>=stamp) return false;
		if(e->pending && !e->pending->done.Load() && !e->pending->cancelled.Load())
		{
			if(e->pending->stamp>=stamp) return false; // same or newer state already queued (stamps only grow)
			e->pending->cancelled.Set(true); // superseded by a newer edit
		}
		task=NewObj(ShaderBallTask) iferr_return;
		task->graph=graph;task->solo=solo;task->width=Int32(size.x);task->height=Int32(size.y);task->stamp=stamp;task->refresh=refresh;if(hintHeavy && !e->learned) e->heavy=true;
		task->heavy=e->heavy;task->urgent=urgent;
		e->pending=task;
	}
	SubmitMaterialBall(maxon::StrongRef<MaterialBallTask>(task)) iferr_return;
	return true;
}
// Live queued/running task for exactly this state (shared: the provider must not cancel it).
static maxon::StrongRef<ShaderBallTask> PendingBall(const maxon::nodes::NodesGraphModelRef& graph,const maxon::NodePath& solo,const maxon::IntVector2d& size,UInt stamp)
{
	maxon::ScopedLock lock(g_ballCacheLock);
	BallCacheEntry* e=FindBallEntry(graph,solo,size,false);
	if(e && e->pending && e->pending->stamp>=stamp && !e->pending->done.Load() && !e->pending->cancelled.Load()) return e->pending;
	return maxon::StrongRef<ShaderBallTask>();
}
// Prefetch: Cinema runs only a few preview providers at a time, which left the warm
// workers idle. On a Material Manager request, queue every Cyclex material of the active
// document (Material Manager order) ourselves; providers then adopt or hit the cache.
static maxon::AtomicInt64 g_ballPrefetchMs;
static void PrefetchDocumentBalls(const maxon::IntVector2d& size)
{
	const Int64 now=Int64(GeGetMilliSeconds());
	if(now-g_ballPrefetchMs.Load()<1000) return;
	g_ballPrefetchMs.Set(now);
	iferr(auto job=maxon::JobRef::Create([size]()->maxon::Result<void>
	{
		iferr_scope;
		BaseDocument* doc=GetActiveDocument();
		if(!doc) return maxon::OK;
		Int64 queued=0;
		for(BaseMaterial* m=doc->GetFirstMaterial();m;m=m->GetNext())
		{
			if(!m->IsNodeBased()) continue;
			NodeMaterial* nm=static_cast<NodeMaterial*>(m);
			if(!nm->HasSpace(kSpace)) continue;
			iferr(maxon::nodes::NodesGraphModelRef graph=nm->GetGraph(kSpace)) {continue;}
			else if(graph!=nullptr && SubmitBackgroundBall(graph,maxon::NodePath(),size,graph.GetModificationStamp(),false,m->GetDataInstanceRef().GetInt32(kCyclexBallCostId,-1)>=16)) ++queued;
		}
		if(queued) FeedbackDeferred(FeedbackLevel::Info,"preview.material.prefetch"_s,String("Shader balls queued for the document: ")+String::IntToString(queued)+
			String(" size=")+String::IntToString(size.x)+String(" total_prefetched=")+String::IntToString(g_ballPrefetched.SwapAdd(queued)+queued)+
			String(" adopted=")+String::IntToString(g_ballAdopted.Load())+String(" own=")+String::IntToString(g_ballOwn.Load()));
		return maxon::OK;
	})) {return;}
	else job.Enqueue(maxon::JobQueueRef::GetMainThreadQueue());
}
void ShaderBallTask::Completed()
{
	iferr_scope_handler {return;};
	if(!ok) return;
	auto pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
	pixels->Resize(Int(width)*height) iferr_return;
	for(Int i=0;i<Int(width)*height;++i) (*pixels)[i]=maxon::nodes::SampleFloat32(rgba[i*4],rgba[i*4+1],rgba[i*4+2],1);
	{
		maxon::ScopedLock lock(g_ballCacheLock);
		BallCacheEntry* e=FindBallEntry(graph,solo,maxon::IntVector2d(width,height),true);
		if(!e) return;
		e->pixels=pixels;e->stamp=stamp;
		if(renderMs>0){e->heavy=renderMs>400;e->learned=true;} // measured cost beats the converter hint
		if(refresh) e->refreshedAt=GeGetMilliSeconds();
	}
	if(!refresh) return;
	const maxon::nodes::NodesGraphModelRef g=graph;
	auto job=maxon::JobRef::Create([g]()->maxon::Result<void>
	{
		BaseMaterial* material=NodeMaterial::GetMaterial(g);
		if(material) material->Update(true,false); // re-request the thumbnail -> cache hit
		return maxon::OK;
	}) iferr_return;
	job.Enqueue(maxon::JobQueueRef::GetMainThreadQueue());
}
static void ShutdownBallQueue()
{
	ShutdownMaterialBallSession();
	maxon::ScopedLock lock(g_ballCacheLock);
	DeleteObj(g_ballCache);
}
// Temporary diagnostics for empty Node Editor balls (Material Output): one line per event.
static void BallDiag(const String& what,Bool graph,const maxon::IntVector2d& size,Bool progressive)
{
	FeedbackDeferred(FeedbackLevel::Info,"preview.ball.diag"_s,what+String(" graph=")+String::IntToString(graph?1:0)+
		String(" size=")+String::IntToString(size.x)+String("x")+String::IntToString(size.y)+String(" progressive=")+String::IntToString(progressive?1:0));
}
static void BallDiag(const Char* what,Bool graph,const maxon::IntVector2d& size,Bool progressive){BallDiag(String(what),graph,size,progressive);}
ShaderBallPreview::~ShaderBallPreview(){FinishQuick();} // tasks are shared (cache/prefetch): never cancelled here
static maxon::AtomicInt64 g_ballQuickLastMs; // last CPU-ball activity (request or finish)
// CPU-ball timing, reported every 25 balls (microseconds accumulated).
static maxon::AtomicInt64 g_quickCount,g_quickSetupUs,g_quickDrawUs;
static void NoteQuickTiming(Float64 setupMs,Float64 drawMs)
{
	g_quickSetupUs.SwapAdd(Int64(setupMs*1000));g_quickDrawUs.SwapAdd(Int64(drawMs*1000));
	const Int64 n=g_quickCount.SwapIncrement()+1;
	if(n%25) return;
	FeedbackDeferred(FeedbackLevel::Info,"preview.material.quick"_s,String("CPU balls=")+String::IntToString(n)+
		String(" avg_setup_ms=")+String::FloatToString(Float(g_quickSetupUs.Load())/1000.0/Float(n))+
		String(" avg_draw_ms=")+String::FloatToString(Float(g_quickDrawUs.Load())/1000.0/Float(n)));
}
void ShaderBallPreview::FinishQuick()
{
	if(!_quickPending) return;
	_quickPending=false;g_ballQuickPending.SwapDecrement();
	g_ballQuickLastMs.Set(Int64(GeGetMilliSeconds()));
}
// N10/N11 gate: Cycles waits until every requested material shows its CPU ball and the
// requests have settled (400 ms), so the first round is all CPU balls, then refinement.
// N10 instant CPU ball: off. With warm parallel workers and no refresh loop the Cycles
// ball is fast enough; the CPU round only caused duplicate requests. Code kept for later.
static constexpr Bool kCpuBalls=false;
static Bool BallsMayRender()
{
	// Time-based yield only (no counters that could get stuck): Cycles takes the next
	// material once CPU-ball requests have been quiet for 150 ms. Capture is ~15 ms now,
	// so both run side by side; this only keeps the first CPU round ahead.
	return !kCpuBalls || GeGetMilliSeconds()-Float64(g_ballQuickLastMs.Load())>150;
}
MAXON_METHOD maxon::Result<void>
ShaderBallPreview::Initialize(maxon::DataDictionaryObjectRef request, maxon::Int numThreads)
{
	iferr_scope_handler { _size=maxon::IntVector2d(64,64);_stage=2;_final=true;return maxon::OK; };
	_size=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTURESIZE,maxon::IntVector2d(128,128));
	_size.x=Max(Int(16),Min(Int(512),_size.x));_size.y=Max(Int(16),Min(Int(512),_size.y));
	const maxon::GraphNode subject=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,maxon::GraphNode());
	_square=nullptr;
	{
		// Material Output (or the material itself) whose Surface is fed by a texture/colour
		// node: show that node's flat texture preview, a square, not a shader ball.
		maxon::GraphNode source;
		iferr(source=SquareSurfaceSource(subject)) {source=maxon::GraphNode();}
		if(source.IsValid())
		{
			Bool texture=false;
			iferr(texture=ConfigureNodeTexturePreview(request,source)) {texture=false;}
			if(texture)
			{
				request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,source) iferr_return;
				_square=ViewportTextureProvider::GetClass().Create() iferr_return;
				_square.Initialize(request,numThreads) iferr_return;
				return maxon::OK;
			}
		}
	}
	iferr(_color=SwatchColor(subject)) {}
	_graph=maxon::Cast<maxon::nodes::NodesGraphModelRef>(subject.GetGraph());
	iferr(_solo=BallSoloPath(subject)) {_solo=maxon::NodePath();}
	{
		// Diagnostic: what Cinema hands the ball provider (Material Output vs Surface).
		String what=String("init subject=")+(subject.IsValid()?String("valid kind=")+String::IntToString(Int64(subject.GetKind()))+String(" path=")+String(subject.GetPath().ToString()):String("invalid"));
		what+=String(" asset=")+String(request.Get(maxon::Id("NODE_ASSET_ID"),maxon::Id()).ToString());
		BallDiag(what,_graph!=nullptr,_size,request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::PROGRESSIONTHRESHOLD,Int(1))!=0);
	}
	_stage=0;_final=false;_start=GeGetMilliSeconds();
	_flip=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::FLIPVERTICALLY,false);
	_progressive=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::PROGRESSIONTHRESHOLD,Int(1))!=0;
	_task=nullptr;
	if(_graph!=nullptr)
	{
		_stamp=_graph.GetModificationStamp();
		// A finished Cycles ball for this exact state: answer at once.
		const auto cached=CachedBall(_graph,_solo,_size,_stamp);
		if(cached && cached->GetCount()==_size.x*_size.y)
		{
			_pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
			_pixels->CopyFrom(*cached) iferr_return;
			FlipRows();
			_stage=2;_final=true;BallDiag("cache hit",true,_size,_progressive);
			return maxon::OK;
		}
		// Material Manager miss: queue the whole document so all warm workers stay busy.
		if(!_progressive) PrefetchDocumentBalls(_size);
	}
	if(kCpuBalls && _graph!=nullptr && !_quickPending){_quickPending=true;g_ballQuickPending.SwapIncrement();g_ballQuickLastMs.Set(Int64(GeGetMilliSeconds()));}
	// N10: read the PBR channels now (graph access belongs to Initialize, as in the SDK example).
	if(kCpuBalls && _graph!=nullptr) {const Float64 t=GeGetMilliSeconds();iferr(QuickBallSetup(_quick,_graph,_progressive)) {_quick=QuickBall();}_setupMs=GeGetMilliSeconds()-t;}
	return maxon::OK;
}
MAXON_METHOD maxon::Result<void>
ShaderBallPreview::ComputeIteration(const maxon::JobRef parent)
{
	iferr_scope_handler
	{
		FinishQuick();
		FeedbackDeferred(FeedbackLevel::Info,"preview.material"_s,String("Shader ball preview failed, previous image kept: ")+String(err.ToString()));
		_stage=2;_final=true;return maxon::OK;
	};
	if(_square) return _square.ComputeIteration(parent);
	if(_stage==0 && !kCpuBalls) _stage=1; // GPU only: no instant CPU stage
	if(_stage==0)
	{
		// N10 tier 0: analytic CPU ball (milliseconds); flat swatch only if it is unavailable.
		_stage=1;
		maxon::nodes::SamplesFloat32Ref quick;
		Bool drawn=false;
		const Float64 drawStart=GeGetMilliSeconds();
		iferr(drawn=QuickBallRender(_quick,parent,_size,quick))
			{FeedbackDeferred(FeedbackLevel::Info,"preview.material.quick"_s,String("Quick ball unavailable, flat swatch: ")+String(err.ToString()));drawn=false;}
		_quick=QuickBall(); // release baked channels
		NoteQuickTiming(_setupMs,GeGetMilliSeconds()-drawStart);
		if(drawn) _pixels=quick;
		else
		{
			_pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
			_pixels->Resize(_size.x*_size.y) iferr_return;
			for(Int i=0;i<_size.x*_size.y;++i)(*_pixels)[i]=maxon::nodes::SampleFloat32(_color.GetVector(),1);
		}
		FlipRows();
		FinishQuick();
		if(kCpuBalls && !_progressive && _graph!=nullptr)
		{
			// Material Manager takes only the final image: the CPU ball is it for now; the
			// Cycles ball renders in the background and comes back via cache + refresh.
			_stage=2;_final=true;
			SubmitBackgroundBall(_graph,_solo,_size,_stamp,true);
		}
		return maxon::OK;
	}
	if(_stage!=1) return maxon::OK;
	// Every call below is a short poll (<=5 ms): the scheduler slot is handed back at once.
	if(parent.IsCancelled()) return maxon::OK; // the shared task keeps running for the cache
	if(_graph==nullptr){BallDiag("empty: no graph from SUBJECT",false,_size,_progressive);_stage=2;_final=true;return maxon::OK;}
	if(!_task)
	{
		// Adopt the prefetched/queued task for this exact state; otherwise queue one. Only the
		// Node Editor (progressive) debounces slider edits; the Material Manager goes at once.
		_task=PendingBall(_graph,_solo,_size,_stamp);
		if(_task){g_ballAdopted.SwapIncrement();return maxon::OK;}
		if(_progressive && GeGetMilliSeconds()-_start<150){GeSleep(5);return maxon::OK;}
		if(SubmitBackgroundBall(_graph,_solo,_size,_stamp,false,false,_progressive)) g_ballOwn.SwapIncrement();
		_task=PendingBall(_graph,_solo,_size,_stamp);
		if(!_task)
		{
			// Either it finished meanwhile (cache) or submitting failed.
			const auto cached=CachedBall(_graph,_solo,_size,_stamp);
			if(cached && cached->GetCount()==_size.x*_size.y)
			{
				_pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
				_pixels->CopyFrom(*cached) iferr_return;
				FlipRows();
			}
			_stage=2;_final=true;
		}
		return maxon::OK;
	}
	if(!_task->done.Load()){GeSleep(5);return maxon::OK;}
	const Bool ok=_task->ok;
	maxon::StrongRef<ShaderBallTask> task=_task;_task=nullptr;
	if(!ok)
	{
		// A shared task can be superseded by a sibling request with a newer stamp (e.g.
		// Material Output vs. Surface in the Node Editor). Never end with an empty preview:
		// show the newest ball of this material, else queue again (bounded retries).
		const auto latest=LatestBall(_graph,_solo,_size);
		if(latest && latest->GetCount()==_size.x*_size.y)
		{
			_pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
			_pixels->CopyFrom(*latest) iferr_return;
			FlipRows();
			_stage=2;_final=true;
			return maxon::OK;
		}
		if(++_retries<=3) return maxon::OK; // stage stays 1: the next poll re-adopts or re-queues
		BallDiag("empty after retries (task never ok, no cached ball)",_graph!=nullptr,_size,_progressive);
		// Keep one background ball in flight: when it lands, Completed() re-requests the
		// thumbnail (Update -> cache hit), so the Material Manager fills in by itself.
		if(_graph!=nullptr) SubmitBackgroundBall(_graph,_solo,_size,_stamp,true);
		_stage=2;_final=true;
		return maxon::OK;
	}
	_stage=2;_final=true;
	auto pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
	pixels->Resize(_size.x*_size.y) iferr_return;
	// Worker rows are top-down, as written to the Picture Viewer; alpha is ignored (opaque scene).
	const auto& rgba=task->rgba;
	for(Int i=0;i<_size.x*_size.y;++i)
		(*pixels)[i]=maxon::nodes::SampleFloat32(rgba[i*4],rgba[i*4+1],rgba[i*4+2],1);
	_pixels=pixels;
	FlipRows();
	BallDiag("delivered Cycles ball",true,_size,_progressive);
	FeedbackResolved("preview.material"_s,FeedbackContext());
	return maxon::OK;
}
// Cinema flips requests with FLIPVERTICALLY itself; pre-flip so the ball stays upright.
void ShaderBallPreview::FlipRows()
{
	if(!_flip || !_pixels || _pixels->GetCount()!=_size.x*_size.y) return;
	auto& p=*_pixels;
	for(Int y=0;y<_size.y/2;++y)
		for(Int x=0;x<_size.x;++x)
		{
			const Int a=y*_size.x+x,b=(_size.y-1-y)*_size.x+x;
			const auto t=p[a];p[a]=p[b];p[b]=t;
		}
}
MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput>
ShaderBallPreview::TakeOutput()
{
	iferr_scope;
	if(_square) return _square.TakeOutput();
	maxon::nodes::PreviewImageProviderOutput output;
	output._iterationCount=2;output._currentIterationIndex=Max(Int(0),Min(Int(1),_stage-1));output._isFinal=_final;
	if(_pixels)
	{
		maxon::nodes::PreviewImageProviderOutputImage image;
		image._imageSize=_size;image._samplesFloat32Linear=_pixels;image._isFinal=_final;
		output.SetResult(image) iferr_return;
	}
	return output;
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
	_color = SwatchColor(subject) iferr_return; // node, its output port, or Material Output -> Surface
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

#include "material_viewport_diagnostics.inc"
#include "material_viewport_probe.inc"
#include "material_viewport_noise.inc"
#include "material_viewport.inc"
#include "material_ball_quick.inc"

// N7 Node Editor/AM provider: SUBJECT is available here, not at ConfigurePreview.
MAXON_METHOD maxon::Result<void> NodeTexturePreview::Initialize(maxon::DataDictionaryObjectRef request, maxon::Int numThreads)
{
	iferr_scope;
	const auto subject=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,maxon::GraphNode());
	Bool texture=false;
	iferr(texture=ConfigureNodeTexturePreview(request,subject))
	{
		FeedbackDeferred(FeedbackLevel::Info,"preview.node"_s,String("Node preview setup failed, flat swatch: ")+String(err.ToString()));
		texture=false;
	}
	if(texture) {_inner=ViewportTextureProvider::GetClass().Create() iferr_return;}
	else {_inner=MaterialSwatch::GetClass().Create() iferr_return;}
	return _inner.Initialize(request,numThreads);
}
MAXON_METHOD maxon::Result<void> NodeTexturePreview::ComputeIteration(const maxon::JobRef parentThread)
{
	if(!_inner) return maxon::OK;
	return _inner.ComputeIteration(parentThread);
}
MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput> NodeTexturePreview::TakeOutput()
{
	if(!_inner) return maxon::nodes::PreviewImageProviderOutput();
	return _inner.TakeOutput();
}

// Official example's lazy-description processor and registration lifecycle.
MAXON_COMPONENT_CLASS_REGISTER(MaterialNodeSystem, "org.cinecycles.class.nodesystem");
MAXON_COMPONENT_CLASS_REGISTER(MaterialSwatch, "org.cinecycles.class.materialswatch");
MAXON_COMPONENT_CLASS_REGISTER(ShaderBallPreview, "org.cinecycles.class.shaderballpreview");
MAXON_COMPONENT_CLASS_REGISTER(MaterialViewport, "org.cinecycles.class.viewportmaterial");
MAXON_COMPONENT_CLASS_REGISTER(ViewportTextureProvider, "org.cinecycles.class.viewporttextureprovider");
MAXON_COMPONENT_CLASS_REGISTER(NodeTexturePreview, "org.cinecycles.class.nodetexturepreview");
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
#include "description_cache.inc"
static maxon::Result<void>
InitNodeSpace()
{
	iferr_scope_handler
	{
		g_spaceReady = false;
		g_spaceInitError = err.ToString();
		ApplicationOutput("Cyclex node space initialization failed at @: @", g_spaceInitStep, err);
        FeedbackDeferred(FeedbackLevel::Error,"nodespace.initialization"_s,
            String("Cyclex node space initialization failed at ")+String(g_spaceInitStep)+String(": ")+String(g_spaceInitError));
        // Preserve the initialization failure; commands refuse conversion
        // before any document change and expose the original stage/error.
        return err;
	};
	g_spaceInitStep = "UV Context datatype";
	if (!maxon::GetDataType<UvContextToken>())
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "UV Context datatype is unavailable."_s);
	g_spaceInitStep = "Shader datatype";
	if (!maxon::GetDataType<ShaderToken>())
		return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Shader datatype is unavailable."_s);
	g_spaceInitStep = "node system";
	g_nodeClass = MaterialNodeSystem::GetClass().Create() iferr_return;
	g_spaceInitStep = "resource directory";
	const auto resource = maxon::g_maxon.GetUrl().GetDirectory().Append("res"_s).Append("nodes"_s) iferr_return;
	g_spaceInitStep = "node description database";
	PurgeStaleDescriptionCache();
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

#include "material_converter.inc"

Bool CollectRenderAssets(BaseDocument* doc,AssetData* assets)
{
 iferr_scope_handler{FeedbackDeferred(FeedbackLevel::Error,"net.assets"_s,String(err.ToString()));return false;};
 if(!doc||!assets)return false;
 if(!GeIsMainThreadAndNoDrawThread()){
  if(GeIsMainThread()){FeedbackDeferred(FeedbackLevel::Error,"net.assets_context"_s,"Asset collection cannot read graphs during Draw."_s);return false;}
  const auto result=maxon::ExecuteOnMainThread([doc,assets]()->maxon::Result<Bool>{return CollectRenderAssets(doc,assets);},maxon::WAITMODE::RETURN_ON_CANCEL,maxon::Seconds(120));
  Bool ok=false;iferr(ok=result){FeedbackDeferred(FeedbackLevel::Error,"net.assets_context"_s,"Asset collection main-thread request timed out/cancelled; no incomplete network job was submitted."_s);return false;}return ok;
 }
 maxon::BaseArray<AssetEntry> none;
 for(auto* source=doc->GetFirstMaterial();source;source=source->GetNext()){
  convert::Plan plan;plan.source=source;convert::CollectSourceImages(plan,none,true) iferr_return;
  for(const auto& image:plan.sourceImages){const Filename file=cinema::MaxonConvert(image.url);if(!assets->Find(file,source)&&!assets->Add(file,source,NOTOK,false))return false;}
 }
 // SDK/native callbacks own source-file relocation. Also declare RS light
 // resources when their custom RSFile callbacks did not report a reference.
 // NOTOK avoids replacing a compound RSFile value with a bare Filename.
 for(BaseObject *object=doc->GetFirstObject();object;)
 {
  if(object->IsInstanceOf(Orslight))
   for(Int32 id:{REDSHIFT_LIGHT_PHYSICAL_TEXTURE,REDSHIFT_LIGHT_DOME_TEX0,REDSHIFT_LIGHT_IES_PROFILE})
   {
    const String path=LightFileParameter(object,id);
    if(path.IsPopulated())
    {
     const Filename file(path);
     if(!assets->Find(file,object) && !assets->Add(file,object,NOTOK,false))return false;
    }
   }
  if(object->GetDown()){object=object->GetDown();continue;}
  while(object && !object->GetNext())object=object->GetUp();
  if(object)object=object->GetNext();
 }
 return true;
}
// Explicit authoring helper: every selected Cyclex node of the active material that has
// an unconnected UV Context input ("context") gets its own UV Context node connected.
// One graph transaction = one native Undo step; nothing else in the graph changes.
class AddUvContextCommand final : public CommandData
{
public:
	Bool Execute(BaseDocument *doc, GeDialog *) override
	{
		iferr_scope_handler
		{
			GePrint(String("Cyclex Add UV Context: ") + String(err.ToString()));
			MessageDialog("Could not add UV Context. See the Console for details."_s);
			return false;
		};
		if (!doc || !GeIsMainThreadAndNoDrawThread() || !g_spaceReady) return false;
		BaseMaterial *material = doc->GetActiveMaterial();
		auto *nodeMaterial = material && material->IsNodeBased() ? static_cast<NodeMaterial *>(material) : nullptr;
		if (!nodeMaterial || !nodeMaterial->HasSpace(kSpace))
		{
			MessageDialog("Select a Cyclex material and the nodes that should get a UV Context."_s);
			return false;
		}
		const auto& graph = nodeMaterial->GetGraph(kSpace) iferr_return;
		maxon::BaseArray<maxon::GraphNode> targets;
		maxon::GraphModelHelper::GetSelectedNodes(graph, maxon::NODE_KIND::NODE,
			[&targets](const maxon::GraphNode& node) -> maxon::Result<Bool>
			{
				iferr_scope;
				targets.Append(node) iferr_return;
				return true;
			}) iferr_return;
		const auto repository = maxon::AssetInterface::GetBuiltinRepository();
		const auto templ = maxon::nodes::NodesLib::LoadTemplate(repository, maxon::Id("org.cinecycles.node.uv_context")) iferr_return;
		Int added = 0;
		{
			auto transaction = graph.BeginTransaction() iferr_return;
			for (const auto& target : targets)
			{
				const auto input = target.GetInputs().FindChild(maxon::Id("context")) iferr_return;
				if (!input.IsValid()) continue; // Node without UV coordinates.
				const auto source = ImageSource(input, nullptr) iferr_return;
				if (source.IsValid()) continue; // Already driven by a UV Context.
				const auto context = graph.AddChild(maxon::Id(), templ) iferr_return;
				const auto output = context.GetOutputs().FindChild(maxon::Id("context")) iferr_return;
				if (!output.IsValid())
				{
					GePrint("Cyclex Add UV Context: UV Context output port is missing."_s);
					return false;
				}
				output.Connect(input) iferr_return;
				++added;
			}
			if (added) { transaction.Commit() iferr_return; }
		}
		if (!added)
		{
			MessageDialog("No selected node has a free UV Context input (Image, procedural textures, BSDF/Output)."_s);
			return false;
		}
		EventAdd();
		return true;
	}
};
// Selected Triplanar nodes of the active Cyclex material (all of them when none is
// selected) project through a new cube Null: Projection Space = Reference, Mode = Object,
// Reference Object = the Null. The Null sits on the first object using the material,
// sized to it, and is selected so the projection is rotated/scaled with the normal gizmo.
class TriplanarReferenceNullCommand final : public CommandData
{
public:
	Bool Execute(BaseDocument *doc, GeDialog *) override
	{
		iferr_scope_handler
		{
			GePrint(String("Cyclex Create Triplanar Reference Null: ") + String(err.ToString()));
			MessageDialog("Could not create the Triplanar Reference Null. See the Console for details."_s);
			return false;
		};
		if (!doc || !GeIsMainThreadAndNoDrawThread() || !g_spaceReady) return false;
		BaseMaterial *material = doc->GetActiveMaterial();
		auto *nodeMaterial = material && material->IsNodeBased() ? static_cast<NodeMaterial *>(material) : nullptr;
		if (!nodeMaterial || !nodeMaterial->HasSpace(kSpace))
		{
			MessageDialog("Select a Cyclex material with a Triplanar node."_s);
			return false;
		}
		const auto& graph = nodeMaterial->GetGraph(kSpace) iferr_return;
		const maxon::Id triplanar("org.cinecycles.node.triplanar");
		maxon::BaseArray<maxon::GraphNode> targets;
		maxon::GraphModelHelper::GetSelectedNodes(graph, maxon::NODE_KIND::NODE,
			[&](const maxon::GraphNode& node) -> maxon::Result<Bool>
			{
				iferr_scope;
				const auto asset = node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
				if (asset.Get<0>() == triplanar) { targets.Append(node) iferr_return; }
				return true;
			}) iferr_return;
		if (targets.IsEmpty())
		{
			maxon::GraphModelHelper::FindNodesByAssetId(graph, triplanar, true,
				[&](const maxon::GraphNode& node) -> maxon::Result<Bool> { iferr_scope; targets.Append(node) iferr_return; return true; }) iferr_return;
		}
		if (targets.IsEmpty())
		{
			MessageDialog("The active Cyclex material has no Triplanar node."_s);
			return false;
		}
		// First object using this material: place and size the Null on it.
		Matrix place;Float radius = 100;
		{
			maxon::BaseArray<BaseObject*> pending;Bool found = false;
			if (doc->GetFirstObject()) { pending.Append(doc->GetFirstObject()) iferr_return; }
			while (pending.GetCount() && !found)
			{
				BaseObject *object = nullptr;pending.Pop(&object);
				for (BaseTag *tag = object->GetFirstTag(); tag && !found; tag = tag->GetNext())
					if (tag->IsInstanceOf(Ttexture) && static_cast<TextureTag*>(tag)->GetMaterial() == material)
					{
						found = true;
						place.off = object->GetMg() * object->GetMp();
						const Vector r = object->GetRad();
						const Matrix mg = object->GetMg();
						const Vector s(mg.sqmat.v1.GetLength(), mg.sqmat.v2.GetLength(), mg.sqmat.v3.GetLength());
						radius = Max(Float(1), Max(r.x * s.x, Max(r.y * s.y, r.z * s.z)));
					}
				if (object->GetNext()) { pending.Append(object->GetNext()) iferr_return; }
				if (object->GetDown()) { pending.Append(object->GetDown()) iferr_return; }
			}
		}
		BaseObject *null = BaseObject::Alloc(Onull);
		if (!null) return false;
		Bool inserted = false;
		finally { if (!inserted) BaseObject::Free(null); };
		null->SetName("Triplanar Reference"_s);
		null->SetParameter(ConstDescID(DescLevel(NULLOBJECT_DISPLAY)), GeData(Int32(NULLOBJECT_DISPLAY_CUBE)), DESCFLAGS_SET::NONE);
		null->SetParameter(ConstDescID(DescLevel(NULLOBJECT_RADIUS)), GeData(radius), DESCFLAGS_SET::NONE);
		null->SetMg(place);
		if (!doc->StartUndo()) return false;
		finally { doc->EndUndo(); };
		doc->InsertObject(null, nullptr, nullptr);
		inserted = true;
		doc->AddUndo(UNDOTYPE::NEWOBJ, null);
		const maxon::Uuid link = ObjectUuid(null) iferr_return;
		maxon::InternedId reference, object;
		reference.Init(maxon::Id("reference")) iferr_return;
		object.Init(maxon::Id("object")) iferr_return;
		{
			auto transaction = graph.BeginTransaction() iferr_return;
			for (const auto& node : targets)
			{
				const auto space = node.GetInputs().FindChild(maxon::Id("projection_space")) iferr_return;
				const auto mode = node.GetInputs().FindChild(maxon::Id("reference_mode")) iferr_return;
				const auto port = node.GetInputs().FindChild(maxon::Id("reference_link")) iferr_return;
				if (!space.IsValid() || !mode.IsValid() || !port.IsValid())
				{
					const maxon::Result<void> missing = maxon::IllegalStateError(MAXON_SOURCE_LOCATION,
						"Triplanar reference ports are missing (restart Cinema 4D after a plugin update)."_s);
					missing iferr_return;
				}
				space.SetPortValue(reference) iferr_return;
				mode.SetPortValue(object) iferr_return;
				port.SetPortValue(link) iferr_return;
			}
			transaction.Commit() iferr_return;
		}
		doc->SetActiveObject(null, SELECTION_NEW);
		material->Message(MSG_UPDATE);
		EventAdd();
		return true;
	}
};
Bool
RegisterMaterialCommands()
{
	AutoAlloc<BaseBitmap> importIcon;
	BaseBitmap *importBitmap = importIcon && LoadCyclexIcon(importIcon, "cyclex_import_asset"_s) ? static_cast<BaseBitmap *>(importIcon) : nullptr;
	return RegisterCommandPlugin(kCinecyclesMaterialCommandId,
															 "Principled BSDF"_s,
															 PLUGINFLAG_HIDEPLUGINMENU,
															 nullptr,
															 "Create Principled BSDF: Cycles node material with Cycles node names"_s,
															 NewObjClear(CreateMaterialCommand)) &&
		RegisterCommandPlugin(kCinecyclesStandardMaterialCommandId,
			"Cyclex"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex: the same Cycles material as Principled BSDF, with Cinema / Redshift-style node names"_s,
			NewObjClear(CreateMaterialCommand, true)) &&
		RegisterCommandPlugin(kCinecyclesParticleMaterialCommandId,
			"Cyclex Particle Material"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Particle Color/Alpha material; assign it explicitly to a particle group"_s,
			NewObjClear(CreateMaterialCommand, true, true)) &&
		// Blender-style presets: one Cyclex material type, the BSDF node already wired
		// to Material Output (Blender has no per-BSDF material types).
		RegisterCommandPlugin(kCyclexToonMaterialCommandId,
			"Cyclex Toon"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: Toon BSDF -> Material Output"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.toon", "Cyclex Toon")) &&
		RegisterCommandPlugin(kCyclexGlassMaterialCommandId,
			"Cyclex Glass"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: Glass BSDF -> Material Output"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.glass", "Cyclex Glass")) &&
		RegisterCommandPlugin(kCyclexMetallicMaterialCommandId,
			"Cyclex Metallic"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: Metallic BSDF -> Material Output"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.metallic", "Cyclex Metallic")) &&
		RegisterCommandPlugin(kCyclexTranslucentMaterialCommandId,
			"Cyclex Translucent"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: Translucent BSDF -> Material Output"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.translucent", "Cyclex Translucent")) &&
		RegisterCommandPlugin(kCyclexVolumeMaterialCommandId,
			"Cyclex Volume (Principled)"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: Principled Volume -> Material Output Volume (fog/smoke inside a closed mesh)"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.principled_volume", "Cyclex Volume")) &&
		RegisterCommandPlugin(kCyclexVolumeScatterMaterialCommandId,
			"Cyclex Volume Scatter"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: Volume Scatter -> Material Output Volume"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.volume_scatter", "Cyclex Volume Scatter")) &&
		RegisterCommandPlugin(kCyclexVolumeAbsorptionMaterialCommandId,
			"Cyclex Volume Absorption"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: Volume Absorption -> Material Output Volume (tinted glass-like medium)"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.volume_absorption", "Cyclex Volume Absorption")) &&
		RegisterCommandPlugin(kCyclexPrincipledHairMaterialCommandId,
			"Cyclex Principled Hair"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: Principled Hair BSDF -> Material Output (splines/Hair rendered as curves)"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.principled_hair", "Cyclex Principled Hair")) &&
		RegisterCommandPlugin(kCyclexHairBsdfMaterialCommandId,
			"Cyclex Hair BSDF"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Create Cyclex material: legacy Hair BSDF (reflection/transmission) -> Material Output"_s,
			NewObjClear(CreateMaterialCommand, "org.cinecycles.node.hair_bsdf", "Cyclex Hair BSDF")) &&
		RegisterCommandPlugin(kCyclexAddUvContextCommandId,
			"Cyclex: Add UV Context"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Connect a new UV Context to every selected Cyclex node with a free UV Context input"_s,
			NewObjClear(AddUvContextCommand)) &&
		RegisterCommandPlugin(kCyclexTriplanarReferenceNullCommandId,
			"Cyclex: Create Triplanar Reference Null"_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"New cube Null linked as Reference Object of the selected Triplanar nodes (all Triplanars of the active material when none is selected)"_s,
			NewObjClear(TriplanarReferenceNullCommand)) &&
		RegisterCommandPlugin(kCinecyclesConvertMaterialCommandId,
			"Convert Scene to Cyclex..."_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
			"Convert materials, prepare light/camera tags and select the Cyclex renderer"_s,
			NewObjClear(convert::Command)) &&
		RegisterCommandPlugin(kCyclexImportAssetCommandId,
			"Import Asset and Convert"_s, PLUGINFLAG_HIDEPLUGINMENU, importBitmap,
			"Load the assets selected in the Asset Browser and convert their new materials to Cyclex"_s,
			NewObjClear(convert::ImportAssetCommand));
}
// Plugin end: stop queued/running shader ball renders before thread services end.
void ShutdownMaterialBalls(){ShutdownBallQueue();}
Bool MaterialBallsMayRender(){return BallsMayRender();}
}
