// Adapted from Maxon example.nodes/source/space, copyright MAXON Computer GmbH.
// SDK example terms retained; see licenses/PROVENANCE.md. New glue GPL-3.0-or-later.
#pragma once
#include "maxon/node_spaces.h"
#include "maxon/nodes_corenodes_base.h"
#include "maxon/previewimageprovider.h"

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
	maxon::Id _type;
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
