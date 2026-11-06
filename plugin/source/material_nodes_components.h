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

namespace cinecycles
{
class MaterialNodeSystem : public maxon::Component<MaterialNodeSystem, maxon::nodes::NodeSystemClassInterface>
{
	MAXON_COMPONENT(FINAL, maxon::nodes::BaseCoreNodesNodeSystemClass().GetClass());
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
// N9: material-level preview rendered by Cycles on res/preview/Shaderball.c4d.
// Iteration 0 is the flat swatch (instant), iteration 1 the shader ball render.
class ShaderBallPreview : public maxon::Component<ShaderBallPreview, maxon::nodes::PreviewImageProviderInterface>
{
	MAXON_COMPONENT(NORMAL);
public:
	MAXON_METHOD maxon::Result<void> Initialize(maxon::DataDictionaryObjectRef request, maxon::Int numThreads);
	MAXON_METHOD maxon::Result<void> ComputeIteration(const maxon::JobRef parentThread);
	MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput> TakeOutput();
private:
	maxon::IntVector2d _size;
	maxon::Color32 _color = maxon::Color32(0.8);
	maxon::nodes::NodesGraphModelRef _graph;
	maxon::nodes::SamplesFloat32Ref _pixels;
	maxon::Int _stage = 0;
	maxon::Bool _final = false;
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
