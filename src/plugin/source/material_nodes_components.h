// Adapted from Maxon example.nodes/source/space, copyright MAXON Computer GmbH.
// SDK example terms retained; see licenses/PROVENANCE.md. New glue GPL-3.0-or-later.
#pragma once
#include "maxon/node_spaces.h"
#include "maxon/nodes_corenodes_base.h"
#include "maxon/previewimageprovider.h"
#include "maxon/parallelfor.h"
#include <atomic>
#include "material_viewport_plan.h"
#include "feedback.h"
#include "scene_bridge.h"

namespace cinecycles
{
class MaterialNodeSystem : public maxon::Component<MaterialNodeSystem, maxon::nodes::NodeSystemClassInterface>
{
	MAXON_COMPONENT(FINAL, maxon::nodes::BaseCoreNodesNodeSystemClass().GetClass());
public:
	// Material Output Surface accepts colour/value wires (rendered as Emission, as in Blender).
	MAXON_METHOD maxon::Result<maxon::CONVERSION_FLAGS> GetConversionFlags(const maxon::DataType& dest, const maxon::DataType& src) const;
	MAXON_METHOD maxon::Result<maxon::Data> Convert(const maxon::DataType& dest, const maxon::ConstDataPtr& value) const;
};
class MaterialSwatch : public maxon::Component<MaterialSwatch, maxon::nodes::PreviewImageProviderInterface>
{
	MAXON_COMPONENT(NORMAL);

public:
	MAXON_METHOD maxon::Result<void> Initialize(maxon::DataDictionaryObjectRef request, maxon::Int numThreads);
	MAXON_METHOD maxon::Result<void> ComputeIteration(const maxon::JobRef parentThread);
	MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput> TakeOutput();

private:
	maxon::IntVector2d _size;
	maxon::Color32 _color = maxon::Color32(0.8);
	maxon::nodes::SamplesFloat32Ref _pixels;
};
// N10: instant CPU shader ball. PBR channels come from our viewport exchange
// (constants + baked dynamic channels); the sphere is shaded analytically.
struct QuickBall
{
	maxon::Vector base = maxon::Vector(0.8), emission = maxon::Vector(0);
	maxon::Float metal = 0, rough = 0.5, specular = 0.5, emissionWeight = 0, alpha = 1, transmission = 0;
	maxon::Bool ready = false, baking = false;
	maxon::nodes::PreviewImageProviderRef bake;
	struct Channel { maxon::Id id; maxon::IntVector2d size; maxon::nodes::SamplesFloat32ConstRef pixels; };
	maxon::BaseArray<Channel> channels; // dynamic channels after baking
};
// One queued Cycles ball render, shared by the provider (polls) and the N11 session.
struct ShaderBallTask : public MaterialBallTask
{
	maxon::nodes::NodesGraphModelRef graph;
	maxon::NodePath solo;           // BSDF node previewed on its own (empty: whole material)
	maxon::UInt stamp = 0;          // graph modification stamp at request time
	maxon::Bool refresh = false;    // Material Manager: ask Cinema to re-request the thumbnail
	cinema::BaseMaterial* CloneMaterial() override;
	const cinema::BaseDocument* Document() override;
	void Completed() override;      // stores the Cycles ball in the preview cache
};
// N9: material-level preview rendered by Cycles on res/preview/Shaderball.c4d.
// Iteration 0 is the flat swatch (instant), 1 a quick low-resolution ball, 2 the full ball.
// Full renders wait until every pending quick pass is done, so all thumbnails appear first.
class ShaderBallPreview : public maxon::Component<ShaderBallPreview, maxon::nodes::PreviewImageProviderInterface>
{
	MAXON_COMPONENT(NORMAL);
public:
	~ShaderBallPreview();
	MAXON_METHOD maxon::Result<void> Initialize(maxon::DataDictionaryObjectRef request, maxon::Int numThreads);
	MAXON_METHOD maxon::Result<void> ComputeIteration(const maxon::JobRef parentThread);
	MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput> TakeOutput();
private:
	maxon::IntVector2d _size;
	maxon::Color32 _color = maxon::Color32(0.8);
	maxon::nodes::NodesGraphModelRef _graph;
	maxon::NodePath _solo; // BSDF node that is not the Surface source: its own ball
	maxon::nodes::SamplesFloat32Ref _pixels;
	maxon::Int _stage = 0;
	maxon::Bool _final = false;
	maxon::Bool _quickPending = false; // counted in the global quick-pass queue
	QuickBall _quick;
	// The Cycles render runs on the plugin's own serial queue; ComputeIteration only polls,
	// so preview scheduler slots stay free for node/Attribute Manager previews (SDK advice).
	maxon::StrongRef<ShaderBallTask> _task;
	maxon::Float64 _start = 0; // ms, Initialize time (debounce / quick-pass grace)
	maxon::Bool _flip = false; // Node Editor requests flip; the ball is already top-down
	maxon::Bool _progressive = true; // false: Material Manager wants the final image only
	maxon::UInt _stamp = 0;          // graph modification stamp (cache freshness)
	maxon::Float64 _setupMs = 0;     // CPU-ball setup time (diagnostics)
	maxon::Int _retries = 0;         // re-queues after a superseded shared task
	// Texture/colour wired straight into Material Output Surface: flat square of that node
	// (the node texture preview) instead of a ball.
	maxon::nodes::PreviewImageProviderRef _square;
	void FlipRows();
	void FinishQuick();
};
// N7 for the Node Editor/AM: Cinema configures node previews with NODE_ASSET_ID only and
// supplies SUBJECT at Initialize. This provider builds the CPU texture program then and
// forwards to ViewportTextureProvider (or the flat swatch when the node is unsupported).
class NodeTexturePreview : public maxon::Component<NodeTexturePreview, maxon::nodes::PreviewImageProviderInterface>
{
	MAXON_COMPONENT(NORMAL);
public:
	MAXON_METHOD maxon::Result<void> Initialize(maxon::DataDictionaryObjectRef request, maxon::Int numThreads);
	MAXON_METHOD maxon::Result<void> ComputeIteration(const maxon::JobRef parentThread);
	MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput> TakeOutput();
private:
	maxon::nodes::PreviewImageProviderRef _inner;
};
class MaterialViewport : public maxon::Component<MaterialViewport, maxon::nodes::MaterialExchangeInterface>
{
	MAXON_COMPONENT(NORMAL);

public:
	MAXON_METHOD maxon::Result<void> Initialize(const maxon::Id& intent,
																							const maxon::Id& materialType,
																							const maxon::nodes::NodesGraphModelRef& graph,
																							const maxon::NodePath& endNodePath,
																							const maxon::NodePath& soloNodePath);
	MAXON_METHOD maxon::Result<maxon::DataDictionary> GetMaterialParameters();
	MAXON_METHOD maxon::Result<void> ConfigureTextureProviderRequest(maxon::DataDictionaryObjectRef request);

private:
	maxon::nodes::NodesGraphModelRef _graph;
	maxon::NodePath _end;
	maxon::Id _type, _intent;
	maxon::NodePath _solo;
	maxon::Spinlock _planLock;
	ViewportBakePlan _plan;
	cinema::UInt64 _diagnosticId = 0;
	FeedbackContext _diagnosticContext;
};
class ViewportTextureProvider : public maxon::Component<ViewportTextureProvider, maxon::nodes::PreviewImageProviderInterface>
{
	MAXON_COMPONENT(NORMAL);
public:
	MAXON_METHOD maxon::Result<void> Initialize(maxon::DataDictionaryObjectRef request, maxon::Int numThreads);
	MAXON_METHOD maxon::Result<void> ComputeIteration(const maxon::JobRef parentThread);
	MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput> TakeOutput();
private:
	struct ResultImage
	{
		maxon::Id id;
		maxon::IntVector2d size;
		maxon::nodes::SamplesFloat32ConstRef pixels;
	};
	maxon::Result<void> Decode(ViewportDecodedImage&, const maxon::JobRef&);
	maxon::Result<void> Prepare(const maxon::JobRef&);
	void ComputeRow(const ViewportChannelProgram&, ViewportEvaluation&, maxon::nodes::SamplesFloat32&, const maxon::IntVector2d&, maxon::Int) const;
	maxon::nodes::SampleFloat32 Evaluate(const ViewportChannelProgram&, cinema::UInt32 node,
		cinema::UInt32 output, cinema::Float u, cinema::Float v, cinema::UInt32 depth, ViewportEvaluation&) const;
	maxon::nodes::SampleFloat32 EvaluateNode(const ViewportChannelProgram&, cinema::UInt32 node,
		cinema::UInt32 output, cinema::Float u, cinema::Float v, cinema::UInt32 depth, ViewportEvaluation&) const;
	maxon::nodes::SampleFloat32 Input(const ViewportChannelProgram&, cinema::UInt32 node,
		cinema::UInt32 socket, cinema::Float u, cinema::Float v, cinema::UInt32 depth, ViewportEvaluation&) const;
	cinema::UInt64 _diagnosticId = 0;
	FeedbackContext _diagnosticContext;
	maxon::BaseArray<ViewportChannelProgram> _programs;
	maxon::BaseArray<ViewportDecodedImage> _images;
	maxon::BaseArray<maxon::IntVector2d> _resolutions;
	maxon::BaseArray<ResultImage> _pending;
	maxon::IntVector2d _requested;
	maxon::Int _resize = 0, _last = -1;
	maxon::Bool _progressive = true, _prepared = false, _terminal = false, _single = false;
};
class MaterialNodeSpace : public maxon::Component<MaterialNodeSpace, maxon::nodes::NodeSpaceInterface>
{
	MAXON_COMPONENT(NORMAL, maxon::nodes::NodeSpaceBaseClass);

public:
	MAXON_METHOD maxon::Result<void> Init(maxon::DataDictionary data);
	static maxon::Result<void> CreateGraph(const maxon::nodes::NodesGraphModelRef& graph);
	static maxon::Result<void> ConfigurePreview(maxon::DataDictionaryObjectRef request);
};
}
