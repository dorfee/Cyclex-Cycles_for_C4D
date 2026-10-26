// SPDX-License-Identifier: GPL-3.0-or-later
// Reuses scene_builder's attributed Blender/Cycles node and corner-normal paths.
// Entity map, parameter dispatch, ranges and native validation are Cinecycles glue.
// Graph clone/connect follows Cycles scene/shader_graph.cpp::copy_nodes.
// SPDX-FileCopyrightText: 2011-2022 Blender Foundation (that adapter), Apache-2.0.
#pragma once
#include "shared/scene_delta_model.h"
#include "worker/scene_builder.h"
#include "shared/object_settings.h"
#include <unordered_map>
#include <algorithm>
#include <cmath>

namespace cinecycles::worker
{
namespace d = cinecycles::delta;
struct ShaderHandle
{
	ccl::Shader *shader = nullptr;
	// Cycles finalizes/optimizes the submitted graph. Retain a separate editable
	// graph; never keep pointers into that optimized, possibly folded graph.
	ccl::unique_ptr<ccl::ShaderGraph> editable;
	std::map<unsigned, ccl::ShaderNode *> nodes;
	d::Bytes structure;
	d::U64 submittedHash = 0;
};
struct ObjectHandle
{
	ccl::Mesh *mesh = nullptr;
	ccl::Object *object = nullptr;
	std::vector<d::U64> slots;
	std::vector<d::U64> assignmentSlots;
	d::Value bindingMetadata;
	std::vector<ccl::ustring> uvAttributes;
};
struct LampHandle
{
	ccl::Light *light = nullptr;
	ccl::Object *object = nullptr;
	unsigned type = 99;
};
struct DeltaScene
{
	std::map<d::U64, ShaderHandle> materials;
	std::map<d::U64, ObjectHandle> objects;
	std::map<d::U64, LampHandle> lights;
	ccl::Shader *clay = nullptr;
	ccl::Shader *lampShader = nullptr;
	d::U64 meshUploads = 0, transformUpdates = 0, materialUpdates = 0, lightUpdates = 0, uvUploads = 0;
	d::U64 materialStructures = 0, materialSocketUpdates = 0;
	d::U64 objectPropertyUpdates = 0;
	d::U64 assignmentUpdates = 0, bindingMetadataUpdates = 0;
	static ccl::ustring UvName(unsigned ordinal)
	{
		return ccl::ustring("cinecycles_uv_" + std::to_string(ordinal));
	}
	static void InvalidateTangents(ObjectHandle& h)
	{
		auto& attributes = h.mesh->attributes;
		attributes.remove(ccl::ATTR_STD_UV_TANGENT);
		attributes.remove(ccl::ATTR_STD_UV_TANGENT_SIGN);
		attributes.remove(ccl::ATTR_STD_UV_TANGENT_UNDISPLACED);
		attributes.remove(ccl::ATTR_STD_UV_TANGENT_SIGN_UNDISPLACED);
		for (const auto& name : h.uvAttributes)
			for (const char *suffix : { ".tangent", ".tangent_sign", ".undisplaced_tangent", ".undisplaced_tangent_sign" })
				attributes.remove(ccl::ustring(name.string() + suffix));
	}
	void UvAttributes(ccl::Scene& scene, ObjectHandle& h, const d::Bytes *bytes)
	{
		InvalidateTangents(h);
		for (const auto& name : h.uvAttributes)
			h.mesh->attributes.remove(name);
		h.mesh->attributes.remove(ccl::ATTR_STD_UV);
		h.uvAttributes.clear();
		if (bytes)
		{
			const auto *p = bytes->data();
			const unsigned faces = d::R32(p + 4);
			unsigned cursor = d::kUvHeader;
			for (unsigned map = 0; map < d::R32(p + 16); ++map)
			{
				const unsigned ordinal = d::R32(p + cursor), nameBytes = d::R32(p + cursor + 4);
				cursor += 8 + nameBytes;
				const auto name = UvName(ordinal);
				auto *attr = h.mesh->attributes.add(name, ccl::TypeFloat2, ccl::ATTR_ELEMENT_CORNER);
				auto *coordinates = attr->data_for_write<ccl::float2>();
				for (unsigned corner = 0; corner < faces * 3; ++corner)
					coordinates[corner] = ccl::make_float2(d::RF(p + cursor + corner * 8), d::RF(p + cursor + corner * 8 + 4));
				attr->modified = true;
				h.uvAttributes.push_back(name);
				// Default UV is the first actual UVW tag, never an arbitrary named map.
				// M4a will resolve every MaterialTag to its explicit ordinal attribute.
				if (ordinal == 0)
				{
					auto *defaultUv = h.mesh->attributes.add(ccl::ATTR_STD_UV);
					std::memcpy(defaultUv->data_for_write<ccl::float2>(), coordinates, size_t(faces) * 3 * sizeof(ccl::float2));
					defaultUv->modified = true;
				}
				cursor += faces * 24;
			}
		}
		// No positions/BVH topology change. M7 requests ready MikkTSpace tangents
		// only after the shader graph actually consumes the selected UV map.
		h.mesh->tag_update(&scene, false);
		++uvUploads;
	}
	static const unsigned char *Data(const d::Model& m, unsigned kind, d::U64 id, unsigned field)
	{
		const auto *p = m.Get(kind, id, field);
		if (!p)
			throw std::runtime_error("Missing validated entity field");
		return p->data();
	}
	static ccl::float3 Vec(const unsigned char *p)
	{
		return ccl::make_float3(d::RF(p), d::RF(p + 4), d::RF(p + 8));
	}
	static ccl::Transform Tfm(const unsigned char *p)
	{
		std::array<float, 12> v{};
		for (unsigned i = 0; i < 12; ++i)
			v[i] = d::RF(p + i * 4);
		return Matrix(v);
	}
	static unsigned ObjectWord(const d::Model& m, d::U64 id, unsigned field, unsigned fallback = 0)
	{
		const auto *v = m.Get(d::Object, id, field);
		return v ? d::R32(v->data()) : fallback;
	}
	static float ObjectFloat(const d::Model& m, d::U64 id, unsigned field, float fallback = 0)
	{
		const auto *v = m.Get(d::Object, id, field);
		return v ? d::RF(v->data()) : fallback;
	}
	static unsigned ObjectVisibility(const d::Model& m, d::U64 id)
	{
		if (!ObjectWord(m, id, 2)) return 0;
		const unsigned portable = ObjectWord(m, id, 3, object_settings::All);
		unsigned visibility = ccl::PATH_RAY_VISIBILITY_ALL;
		// Adapt Blender object_ray_visibility; never serialize engine enum bits.
		const unsigned native[] = { ccl::PATH_RAY_VISIBILITY_CAMERA, ccl::PATH_RAY_VISIBILITY_DIFFUSE,
			ccl::PATH_RAY_VISIBILITY_GLOSSY, ccl::PATH_RAY_VISIBILITY_TRANSMIT,
			ccl::PATH_RAY_VISIBILITY_VOLUME_SCATTER, ccl::PATH_RAY_VISIBILITY_SHADOW };
		for (unsigned i = 0; i < 6; ++i) if (!(portable & (1u << i))) visibility &= ~native[i];
		return visibility; // Preserve Cycles' separate Raycast flag.
	}
	static bool Changed(const d::Model *previous,
											const d::Model& model,
											unsigned kind,
											d::U64 id,
											unsigned field)
	{
		if (!previous)
			return true;
		const auto *a = previous->Get(kind, id, field);
		const auto *b = model.Get(kind, id, field);
		return a != b && (!a || !b || *a != *b);
	}
	void MakeCommon(ccl::Scene& scene)
	{
		if (!clay)
		{
			auto graph = ccl::make_unique<ccl::ShaderGraph>();
			auto *node = graph->create_node<ccl::DiffuseBsdfNode>();
			node->set_color(ccl::make_float3(.8f, .8f, .8f));
			graph->connect(node->output("BSDF"), graph->output()->input("Surface"));
			clay = scene.create_node<ccl::Shader>();
			clay->set_graph(std::move(graph));
			clay->tag_update(&scene);
		}
		if (!lampShader)
		{
			auto graph = ccl::make_unique<ccl::ShaderGraph>();
			auto *node = graph->create_node<ccl::EmissionNode>();
			node->set_color(ccl::make_float3(1, 1, 1));
			node->set_strength(1);
			graph->connect(node->output("Emission"), graph->output()->input("Surface"));
			lampShader = scene.create_node<ccl::Shader>();
			lampShader->set_graph(std::move(graph));
			lampShader->tag_update(&scene);
		}
	}
	static d::Bytes MaterialStructure(const d::Model& model, d::U64 id)
	{
		if (const auto *graph = model.Get(d::Material, id, d::material::kGraphField)) return *graph;
		unsigned char bytes[80];
		const unsigned size = d::material::LegacyGraph(d::R32(Data(model, d::Material, id, 1)), bytes);
		return d::Bytes(bytes, bytes + size);
	}
	static d::Bytes MaterialValue(const d::Model& model, d::U64 id, const d::Bytes& graph, unsigned node, unsigned socket)
	{
		if (model.Get(d::Material, id, d::material::kGraphField))
			return *model.Get(d::Material, id, d::material::Field(node, socket));
		unsigned char legacy[52], value[28];
		std::memcpy(legacy, Data(model, d::Material, id, 1), 4);
		std::memcpy(legacy + 4, Data(model, d::Material, id, 2), 12);
		std::memcpy(legacy + 16, Data(model, d::Material, id, 3), 12);
		for (unsigned f = 4; f <= 9; ++f) std::memcpy(legacy + 28 + (f - 4) * 4, Data(model, d::Material, id, f), 4);
		const unsigned size = d::material::LegacyParameter(legacy, node, socket, value, d::R64(graph.data() + 16));
		return d::Bytes(value, value + size);
	}
	static ccl::ShaderNode *CreateMaterialNode(ccl::ShaderGraph& graph, unsigned type)
	{
		switch (type)
		{
			case d::material::Principled: return graph.create_node<ccl::PrincipledBsdfNode>();
			case d::material::Diffuse: return graph.create_node<ccl::DiffuseBsdfNode>();
			case d::material::Emission: return graph.create_node<ccl::EmissionNode>();
			case d::material::AddClosure: return graph.create_node<ccl::AddClosureNode>();
			case d::material::Color: return graph.create_node<ccl::ColorNode>();
			case d::material::Value: return graph.create_node<ccl::ValueNode>();
			default: throw std::runtime_error("Unsupported validated material node");
		}
	}
	static void ConnectMaterial(ccl::ShaderGraph& graph, const d::Bytes& description,
			const std::map<unsigned, ccl::ShaderNode *>& nodes)
	{
		const auto *p = description.data();
		const unsigned firstLink = d::material::kHeader + d::R32(p + 4) * d::material::kNode;
		for (unsigned i = 0; i < d::R32(p + 8); ++i)
		{
			const auto *link = p + firstLink + i * d::material::kLink;
			const unsigned from = d::R32(link), to = d::R32(link + 8), socket = d::R32(link + 12);
			graph.connect(nodes.at(from)->output(d::material::OutputName(d::material::TypeOf(p, from))),
					nodes.at(to)->input(d::material::InputName(d::material::TypeOf(p, to), socket)));
		}
		const unsigned surface = d::R32(p + 12);
		graph.connect(nodes.at(surface)->output(d::material::OutputName(d::material::TypeOf(p, surface))),
				graph.output()->input("Surface"));
	}
	static void SetMaterialValue(ccl::ShaderNode *node, unsigned type, unsigned socket, const unsigned char *p)
	{
		if (type == d::material::Color) static_cast<ccl::ColorNode *>(node)->set_value(Vec(p));
		else if (type == d::material::Value) static_cast<ccl::ValueNode *>(node)->set_value(d::RF(p));
		else
		{
			auto *input = node->input(d::material::ParameterName(type, socket));
			if (!input) throw std::runtime_error("Pinned Cycles material socket missing");
			if (d::material::ParameterType(type, socket) == d::material::Color3) input->set(Vec(p));
			else input->set(d::RF(p));
		}
	}
	static void GetMaterialValue(ccl::ShaderNode *node, unsigned type, unsigned socket, unsigned char *p)
	{
		if (d::material::ParameterType(type, socket) == d::material::Color3)
		{
			const auto v = type == d::material::Color ? static_cast<ccl::ColorNode *>(node)->get_value() :
					node->get_float3(node->input(d::material::ParameterName(type, socket))->socket_type);
			d::WF(p, v.x); d::WF(p + 4, v.y); d::WF(p + 8, v.z);
		}
		else
		{
			const float v = type == d::material::Value ? static_cast<ccl::ValueNode *>(node)->get_value() :
					node->get_float(node->input(d::material::ParameterName(type, socket))->socket_type);
			d::WF(p, v);
		}
	}
	static bool MaterialTypeMatches(ccl::ShaderNode *node, unsigned type)
	{
		switch (type)
		{
			case d::material::Principled: return node->type == ccl::PrincipledBsdfNode::get_node_type();
			case d::material::Diffuse: return node->type == ccl::DiffuseBsdfNode::get_node_type();
			case d::material::Emission: return node->type == ccl::EmissionNode::get_node_type();
			case d::material::AddClosure: return node->type == ccl::AddClosureNode::get_node_type();
			case d::material::Color: return node->type == ccl::ColorNode::get_node_type();
			case d::material::Value: return node->type == ccl::ValueNode::get_node_type();
			default: return false;
		}
	}
	void Material(ccl::Scene& scene, const d::Model& model, const d::Model *previous, d::U64 id)
	{
		auto& h = materials[id];
		if (h.editable && previous)
		{
			bool same = true;
			auto a = model.fields.lower_bound({ id, d::Material, 0 });
			auto b = previous->fields.lower_bound({ id, d::Material, 0 });
			for (; a != model.fields.end() && a->first.kind == d::Material && a->first.id == id; ++a, ++b)
				if (b == previous->fields.end() || !(a->first == b->first) || a->second != b->second)
				{
					same = false;
					break;
				}
			if (same && (b == previous->fields.end() || b->first.kind != d::Material || b->first.id != id)) return;
		}
		const auto structure = MaterialStructure(model, id);
		bool changed = false;
		if (!h.editable || h.structure != structure)
		{
			h.editable = ccl::make_unique<ccl::ShaderGraph>();
			h.nodes.clear();
			h.structure = structure;
			for (unsigned i = 0; i < d::R32(structure.data() + 4); ++i)
			{
				const auto *n = structure.data() + d::material::kHeader + i * d::material::kNode;
				h.nodes[d::R32(n)] = CreateMaterialNode(*h.editable, d::R32(n + 4));
			}
			ConnectMaterial(*h.editable, structure, h.nodes);
			previous = nullptr;
			changed = true;
			++materialStructures;
		}
		const bool graphSource = model.Get(d::Material, id, d::material::kGraphField) != nullptr;
		const bool sameSource = previous && graphSource == (previous->Get(d::Material, id, d::material::kGraphField) != nullptr);
		for (const auto& [nodeId, node] : h.nodes)
		{
			const unsigned type = d::material::TypeOf(structure.data(), nodeId);
			for (unsigned socket = 1; socket <= d::material::ParameterCount(type); ++socket)
			{
				const auto value = MaterialValue(model, id, structure, nodeId, socket);
				bool different = !sameSource;
				if (sameSource && graphSource)
					different = Changed(previous, model, d::Material, id, d::material::Field(nodeId, socket));
				else if (sameSource)
					different = MaterialValue(*previous, id, structure, nodeId, socket) != value;
				if (!different) continue;
				SetMaterialValue(node, type, socket, value.data() + d::material::kValueHeader);
				changed = true;
				++materialSocketUpdates;
			}
		}
		if (!changed) return;
		// Adapt Cycles ShaderGraph::copy_nodes using public clone/connect: the
		// canonical graph remains unfinalized. Clone only the changed material,
		// not the scene. Scalar edits never recreate its authored topology.
		auto submitted = ccl::make_unique<ccl::ShaderGraph>();
		std::map<unsigned, ccl::ShaderNode *> copies;
		for (const auto& [nodeId, node] : h.nodes) copies[nodeId] = node->clone(submitted.get());
		ConnectMaterial(*submitted, structure, copies);
		d::U64 hash = d::Hash(structure.data(), unsigned(structure.size()));
		for (const auto& [nodeId, node] : copies)
		{
			const unsigned type = d::material::TypeOf(structure.data(), nodeId);
			for (unsigned socket = 1; socket <= d::material::ParameterCount(type); ++socket)
			{
				auto value = MaterialValue(model, id, structure, nodeId, socket);
				GetMaterialValue(node, type, socket, value.data() + d::material::kValueHeader);
				hash = d::Hash(value.data(), unsigned(value.size()), hash);
			}
		}
		if (!h.shader) h.shader = scene.create_node<ccl::Shader>();
		h.shader->set_graph(std::move(submitted));
		h.shader->tag_update(&scene);
		h.submittedHash = hash;
		++materialUpdates;
	}
	void Mesh(ccl::Scene& scene, const d::Model& model, const d::Model *previous, d::U64 id, bool clayChanged)
	{
		auto& h = objects[id];
		const auto *bytes = model.Get(d::Mesh, id, 1);
		const auto *p = bytes->data();
		const unsigned points = d::R32(p), faces = d::R32(p + 4), indices = 16 + points * 12,
									 shading = indices + faces * 12;
		const bool created = !h.mesh;
		if (created)
		{
			h.mesh = scene.create_node<ccl::Mesh>();
			h.object = scene.create_node<ccl::Object>();
			h.object->set_geometry(h.mesh);
			h.object->name = ccl::ustring("Cinecycles:" + std::to_string(id));
		}
		const bool meshChanged = created || Changed(previous, model, d::Mesh, id, 1);
		bool uvLayoutReset = created;
		if (meshChanged)
		{
			const auto *old = previous ? previous->Get(d::Mesh, id, 1) : nullptr;
			const bool topology =
				created || !old || d::R64(old->data() + 8) != d::R64(p + 8) || old->size() != bytes->size();
			if (topology)
			{
				uvLayoutReset = true;
				h.mesh->clear(true);
				h.mesh->resize_mesh(int(points), int(faces));
			}
			auto *position = h.mesh->get_position_for_write();
			bool positionsChanged = topology;
			for (unsigned i = 0; i < points; ++i)
				if (topology || std::memcmp(old->data() + 16 + i * 12, p + 16 + i * 12, 12))
				{
					position[i] = Vec(p + 16 + i * 12);
					positionsChanged = true;
				}
			if (topology)
				for (unsigned i = 0; i < faces * 3; ++i)
					h.mesh->get_triangles()[i] = int(d::R32(p + indices + i * 4));
			bool smooth = false;
			for (unsigned i = 0; i < faces; ++i)
				smooth = smooth || d::R32(p + shading + i * 48 + 8) != 0;
			auto *attr = h.mesh->attributes.find(ccl::ATTR_STD_CORNER_NORMAL);
			if (!smooth && attr)
			{
				h.mesh->attributes.remove(ccl::ATTR_STD_CORNER_NORMAL);
				attr = nullptr;
			}
			if (smooth && !attr)
				attr = h.mesh->attributes.add(ccl::ATTR_STD_CORNER_NORMAL);
			ccl::packed_normal *normals = attr ? attr->data_for_write<ccl::packed_normal>() : nullptr;
			for (unsigned i = 0; i < faces; ++i)
			{
				const auto *surface = p + shading + i * 48;
				const bool faceSmooth = d::R32(surface + 8) != 0;
				h.mesh->get_smooth()[i] = faceSmooth;
				if (!normals)
					continue;
				const auto *tri = p + indices + i * 12;
				const auto flat = ccl::safe_normalize(ccl::cross(position[d::R32(tri + 4)] - position[d::R32(tri)],
																												 position[d::R32(tri + 8)] - position[d::R32(tri)]));
				if (topology || positionsChanged || !old || std::memcmp(old->data() + shading + i * 48, surface, 48))
					for (unsigned j = 0; j < 3; ++j)
						normals[i * 3 + j] = ccl::packed_normal(faceSmooth ? Vec(surface + 12 + j * 12) : flat);
			}
			if (attr)
				attr->modified = true; // Public per-attribute data flag, not AttributeSet's private layout flag.
			if (positionsChanged)
				h.mesh->tag_position_modified();
			h.mesh->tag_update(&scene, topology);
			++meshUploads;
			clayChanged = true; // Binding ranges may have changed independently of topology.
		}
		if (meshChanged)
			InvalidateTangents(h);
		const auto *uv = model.Get(d::Mesh, id, d::kUvField);
		const auto *oldUv = previous ? previous->Get(d::Mesh, id, d::kUvField) : nullptr;
		const bool uvChanged = uv != oldUv && (!uv || !oldUv || *uv != *oldUv);
		if (uvLayoutReset || uvChanged)
			UvAttributes(scene, h, uv);
		const auto *assignmentMap = model.Get(d::Mesh, id, d::binding::kMapField);
		if (clayChanged || created || Changed(previous, model, d::Mesh, id, d::binding::kMapField))
		{
			h.slots.clear();
			h.assignmentSlots.clear();
			if (assignmentMap)
			{
				for (unsigned slot = 0; slot < d::R32(assignmentMap->data() + 16); ++slot)
				{
					const auto *record = d::binding::Slot(assignmentMap->data(), slot);
					h.assignmentSlots.push_back(d::R64(record));
					h.slots.push_back(d::R64(record + 8));
				}
				for (unsigned i = 0; i < faces; ++i) h.mesh->get_shader()[i] = int(d::binding::TriangleSlot(assignmentMap->data(), i));
			}
			else
			{
				for (unsigned i = 0; i < faces; ++i)
				{
					const d::U64 material = d::R64(p + shading + i * 48);
					auto it = std::find(h.slots.begin(), h.slots.end(), material);
					if (it == h.slots.end()) { h.slots.push_back(material); it = h.slots.end() - 1; }
					h.mesh->get_shader()[i] = int(it - h.slots.begin());
				}
			}
			const auto *clayValue = model.Get(d::Settings, 1, 1);
			const bool useClay = clayValue && d::R32(clayValue->data()) != 0;
			ccl::array<ccl::Node *> shaders;
			for (d::U64 material : h.slots)
				shaders.push_back_slow(useClay ? clay : materials.at(material).shader);
			h.mesh->set_used_shaders(shaders);
			h.mesh->tag_update(&scene, false);
			++assignmentUpdates; // Shader slots/indices, not vertex/BVH topology uploads.
		}
		if (created || Changed(previous, model, d::Mesh, id, d::binding::kMetaField))
		{
			auto found = model.fields.find({ id, d::Mesh, d::binding::kMetaField });
			h.bindingMetadata = found == model.fields.end() ? d::Value{} : found->second;
			++bindingMetadataUpdates; // M5/M6 consume per-assignment coordinate metadata.
		}
		bool objectChanged = created;
		if (created || Changed(previous, model, d::Object, id, 1))
		{
			h.object->set_tfm(Tfm(Data(model, d::Object, id, 1)));
			objectChanged = true;
			++transformUpdates;
		}
		bool propertiesChanged = created;
		for (unsigned field = 2; field <= 7; ++field)
			propertiesChanged = propertiesChanged || Changed(previous, model, d::Object, id, field);
		if (propertiesChanged)
		{
			h.object->set_visibility(ObjectVisibility(model, id));
			h.object->set_use_holdout(ObjectWord(model, id, 4) != 0);
			h.object->set_pass_id(int(ObjectWord(model, id, 5)));
			h.object->set_shadow_terminator_geometry_offset(ObjectFloat(model, id, 6, 0.1f));
			h.object->set_shadow_terminator_shading_offset(ObjectFloat(model, id, 7));
			objectChanged = true;
			++objectPropertyUpdates;
		}
		if (objectChanged)
			h.object->tag_update(&scene);
	}
	void Light(ccl::Scene& scene, const d::Model& model, const d::Model *previous, d::U64 id)
	{
		auto& h = lights[id];
		const unsigned type = d::R32(Data(model, d::Light, id, 4));
		bool changed = false;
		for (unsigned f = 1; f <= 11; ++f)
			changed = changed || Changed(previous, model, d::Light, id, f);
		if (h.light && !changed)
			return;
		if (!h.light || type != h.type)
		{
			auto *old = h.light;
			h.light = type ? static_cast<ccl::Light *>(scene.create_node<ccl::AreaLight>())
										 : static_cast<ccl::Light *>(scene.create_node<ccl::PointLight>());
			if (!h.object)
			{
				h.object = scene.create_node<ccl::Object>();
				h.object->name = ccl::ustring("CinecyclesLight:" + std::to_string(id));
			}
			h.object->set_geometry(h.light);
			h.type = type;
			ccl::array<ccl::Node *> shaders;
			shaders.push_back_slow(lampShader);
			h.light->set_used_shaders(shaders);
			if (old)
				scene.delete_node(old);
		}
		h.light->set_strength(Vec(Data(model, d::Light, id, 2)));
		const auto position = Vec(Data(model, d::Light, id, 1));
		if (type)
		{
			auto *area = static_cast<ccl::AreaLight *>(h.light);
			area->set_sizeu(d::RF(Data(model, d::Light, id, 8)));
			area->set_sizev(d::RF(Data(model, d::Light, id, 9)));
			area->set_spread(d::RF(Data(model, d::Light, id, 10)));
			area->set_ellipse(type == 2);
			const auto u = Vec(Data(model, d::Light, id, 5)), v = Vec(Data(model, d::Light, id, 6)),
								 n = Vec(Data(model, d::Light, id, 7));
			h.object->set_tfm(ccl::make_transform(
				u.x, v.x, -n.x, position.x, u.y, v.y, -n.y, position.y, u.z, v.z, -n.z, position.z));
		}
		else
		{
			static_cast<ccl::PointLight *>(h.light)->set_radius(d::RF(Data(model, d::Light, id, 3)));
			h.object->set_tfm(ccl::transform_translate(position));
		}
		h.object->set_visibility(d::R32(Data(model, d::Light, id, 11))
															 ? ccl::PATH_RAY_VISIBILITY_ALL
															 : ccl::PATH_RAY_VISIBILITY_ALL & ~ccl::PATH_RAY_VISIBILITY_CAMERA);
		h.light->tag_update(&scene);
		h.object->tag_update(&scene);
		++lightUpdates;
	}
	void Sync(ccl::Scene& scene, const d::Model& model, const d::Model *previous)
	{
		MakeCommon(scene);
		for (auto it = objects.begin(); it != objects.end();)
			if (!model.Present(d::Object, it->first))
			{
				scene.delete_node(it->second.object);
				scene.delete_node(it->second.mesh);
				it = objects.erase(it);
			}
			else
				++it;
		for (auto it = lights.begin(); it != lights.end();)
			if (!model.Present(d::Light, it->first))
			{
				scene.delete_node(it->second.object);
				scene.delete_node(it->second.light);
				it = lights.erase(it);
			}
			else
				++it;
		for (const auto& [key, value] : model.fields)
			if (key.field == 0 && d::R32(value->data()))
				if (key.kind == d::Material)
					Material(scene, model, previous, key.id);
		const bool clayChanged = Changed(previous, model, d::Settings, 1, 1);
		for (const auto& [key, value] : model.fields)
			if (key.field == 0 && d::R32(value->data()))
			{
				if (key.kind == d::Object)
					Mesh(scene, model, previous, key.id, clayChanged);
				else if (key.kind == d::Light)
					Light(scene, model, previous, key.id);
			}
		for (auto it = materials.begin(); it != materials.end();)
			if (!model.Present(d::Material, it->first))
			{
				scene.delete_node(it->second.shader);
				it = materials.erase(it);
			}
			else
				++it;
		if (Changed(previous, model, d::Camera, 1, 1))
			scene.camera->set_matrix(Tfm(Data(model, d::Camera, 1, 1)));
		if (Changed(previous, model, d::Camera, 1, 2))
			scene.camera->set_fov(d::RF(Data(model, d::Camera, 1, 2)));
		if (Changed(previous, model, d::Camera, 1, 3))
		{
			const bool panorama = d::R32(Data(model, d::Camera, 1, 3)) != 0;
			scene.camera->set_camera_type(panorama ? ccl::CAMERA_PANORAMA : ccl::CAMERA_PERSPECTIVE);
			if (panorama)
				scene.camera->set_panorama_type(ccl::PANORAMA_EQUIRECTANGULAR);
		}
		// Native camera socket setters mark it modified; Session::reset below
		// schedules Camera::update. This pinned Cycles has no Camera::tag_update.
	}
	// Independent comparison reads actual native nodes, not the accepted byte cache.
	bool ValidateNative(ccl::Scene& scene, const d::Model& expected, std::string& error) const
	{
		auto fail = [&](const char *field, d::U64 id)
		{
			error = std::string(field) + " ID=" + std::to_string(id);
			return false;
		};
		auto closeEnough = [](float a, float b, float tolerance = 1.0e-5f)
		{ return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= tolerance * (1 + std::abs(b)); };
		auto vectorNear = [&](ccl::float3 a, const unsigned char *p, float tolerance = 1.0e-5f)
		{
			return closeEnough(a.x, d::RF(p), tolerance) && closeEnough(a.y, d::RF(p + 4), tolerance) &&
						 closeEnough(a.z, d::RF(p + 8), tolerance);
		};
		if (scene.camera->get_matrix() != Tfm(Data(expected, d::Camera, 1, 1)) ||
				!closeEnough(scene.camera->get_fov(), d::RF(Data(expected, d::Camera, 1, 2))))
			return fail("camera", 1);
		if (scene.camera->get_camera_type() !=
				(d::R32(Data(expected, d::Camera, 1, 3)) ? ccl::CAMERA_PANORAMA : ccl::CAMERA_PERSPECTIVE))
			return fail("camera projection", 1);
		std::set<d::U64> objectIds, materialIds, lightIds;
		for (const auto& [key, value] : expected.fields)
			if (key.field == 0 && d::R32(value->data()))
			{
				if (key.kind == d::Object)
					objectIds.insert(key.id);
				else if (key.kind == d::Material)
					materialIds.insert(key.id);
				else if (key.kind == d::Light)
					lightIds.insert(key.id);
			}
		if (objectIds.size() != objects.size() || lightIds.size() != lights.size() ||
				materialIds.size() != materials.size())
			return fail("entity count", 0);
		for (d::U64 id : objectIds)
		{
			auto it = objects.find(id);
			if (it == objects.end())
				return fail("object missing", id);
			const auto& h = it->second;
			if (std::find(scene.objects.begin(), scene.objects.end(), h.object) == scene.objects.end() ||
					h.object->get_geometry() != h.mesh)
				return fail("native object binding", id);
			if (h.mesh->transform_applied)
				return fail("unexpected static geometry transform", id);
			if (h.object->get_tfm() != Tfm(Data(expected, d::Object, id, 1)))
				return fail("object matrix", id);
			if (h.object->get_visibility() != ObjectVisibility(expected, id))
				return fail("visibility", id);
			if (h.object->get_use_holdout() != bool(ObjectWord(expected, id, 4)) ||
					h.object->get_pass_id() != int(ObjectWord(expected, id, 5)) ||
					!closeEnough(h.object->get_shadow_terminator_geometry_offset(), ObjectFloat(expected, id, 6, 0.1f)) ||
					!closeEnough(h.object->get_shadow_terminator_shading_offset(), ObjectFloat(expected, id, 7)))
				return fail("native object properties", id);
			const auto *p = Data(expected, d::Mesh, id, 1);
			const unsigned points = d::R32(p), faces = d::R32(p + 4), indices = 16 + points * 12,
										 shading = indices + faces * 12;
			if (h.mesh->num_verts() != points || h.mesh->num_triangles() != faces)
				return fail("mesh count", id);
			const auto *uv = expected.Get(d::Mesh, id, d::kUvField);
			if (h.uvAttributes.size() != (uv ? d::R32(uv->data() + 16) : 0u))
				return fail("UV map count", id);
			if (uv)
			{
				const auto *u = uv->data();
				unsigned cursor = d::kUvHeader;
				bool hasDefault = false;
				for (unsigned map = 0; map < d::R32(u + 16); ++map)
				{
					const unsigned ordinal = d::R32(u + cursor), nameBytes = d::R32(u + cursor + 4);
					cursor += 8 + nameBytes;
					const auto *attribute = h.mesh->attributes.find(UvName(ordinal));
					if (!attribute || attribute->type != ccl::TypeFloat2 || attribute->element != ccl::ATTR_ELEMENT_CORNER ||
							attribute->size != int(faces * 3) || !attribute->center.data)
						return fail("named UV attribute", id);
					const auto *coordinates = attribute->data<ccl::float2>();
					const auto *standard = ordinal == 0 ? h.mesh->attributes.find(ccl::ATTR_STD_UV) : nullptr;
					if (ordinal == 0 && (!standard || standard->type != ccl::TypeFloat2 ||
							standard->element != ccl::ATTR_ELEMENT_CORNER || standard->size != int(faces * 3) || !standard->center.data))
						return fail("default UV missing", id);
					hasDefault = hasDefault || ordinal == 0;
					for (unsigned corner = 0; corner < faces * 3; ++corner)
					{
						if (coordinates[corner].x != d::RF(u + cursor + corner * 8) ||
								coordinates[corner].y != d::RF(u + cursor + corner * 8 + 4))
							return fail("UV corner value", id);
						if (standard && (standard->data<ccl::float2>()[corner].x != coordinates[corner].x ||
								standard->data<ccl::float2>()[corner].y != coordinates[corner].y))
							return fail("default UV value", id);
					}
					cursor += faces * 24;
				}
				if (!hasDefault && h.mesh->attributes.find(ccl::ATTR_STD_UV))
					return fail("unexpected default UV", id);
			}
			for (unsigned i = 0; i < points; ++i)
				if (!vectorNear(h.mesh->get_position()[i], p + 16 + i * 12))
					return fail("vertex", id);
			for (unsigned i = 0; i < faces * 3; ++i)
				if (h.mesh->get_triangles()[i] != int(d::R32(p + indices + i * 4)))
					return fail("topology", id);
			const auto *attr = h.mesh->attributes.find(ccl::ATTR_STD_CORNER_NORMAL);
			const auto *clayField = expected.Get(d::Settings, 1, 1);
			const bool useClay = clayField && d::R32(clayField->data());
			if (h.mesh->get_used_shaders().size() != h.slots.size())
				return fail("native shader slot count", id);
			for (size_t slot = 0; slot < h.slots.size(); ++slot)
			{
				auto material = materials.find(h.slots[slot]);
				if (material == materials.end())
					return fail("native material missing", id);
				if (h.mesh->get_used_shaders()[slot] != (useClay ? clay : material->second.shader))
					return fail("native shader binding", id);
			}
			const auto *assignments = expected.Get(d::Mesh, id, d::binding::kMapField);
			const auto *metadata = expected.Get(d::Mesh, id, d::binding::kMetaField);
			if (assignments)
			{
				if (h.assignmentSlots.size() != d::R32(assignments->data() + 16) ||
						h.assignmentSlots.size() != h.slots.size() || !h.bindingMetadata || !metadata || *h.bindingMetadata != *metadata)
					return fail("binding metadata/slot count", id);
				for (unsigned slot = 0; slot < h.slots.size(); ++slot)
					if (h.assignmentSlots[slot] != d::R64(d::binding::Slot(assignments->data(), slot)) ||
							h.slots[slot] != d::R64(d::binding::Slot(assignments->data(), slot) + 8))
						return fail("assignment slot identity", id);
			}
			else if (!h.assignmentSlots.empty() || h.bindingMetadata) return fail("unexpected binding metadata", id);
			for (unsigned i = 0; i < faces; ++i)
			{
				const auto *s = p + shading + i * 48;
				if (bool(h.mesh->get_smooth()[i]) != bool(d::R32(s + 8)))
					return fail("face smooth flag", id);
				if (size_t(h.mesh->get_shader()[i]) >= h.slots.size() ||
						(assignments ? unsigned(h.mesh->get_shader()[i]) != d::binding::TriangleSlot(assignments->data(), i) :
						 h.slots[h.mesh->get_shader()[i]] != d::R64(s)))
					return fail("material binding", id);
				if (d::R32(s + 8))
				{
					if (!attr)
						return fail("corner attribute missing", id);
					for (unsigned j = 0; j < 3; ++j)
						if (!vectorNear(attr->data<ccl::packed_normal>()[i * 3 + j].decode(), s + 12 + j * 12, 0.0002f))
							return fail("corner normal", id);
				}
			}
		}
		for (d::U64 id : materialIds)
		{
			auto found = materials.find(id);
			if (found == materials.end())
				return fail("material missing", id);
			const auto& h = found->second;
			const auto structure = MaterialStructure(expected, id);
			const auto *p = structure.data();
			if (!h.shader || !h.editable || h.editable->finalized || h.structure != structure ||
					h.nodes.size() != d::R32(p + 4) || h.editable->nodes.size() != h.nodes.size() + 1 ||
					std::find(scene.shaders.begin(), scene.shaders.end(), h.shader) == scene.shaders.end())
				return fail("native material structure", id);
			d::U64 hash = d::Hash(p, unsigned(structure.size()));
			for (unsigned i = 0; i < d::R32(p + 4); ++i)
			{
				const auto *spec = p + d::material::kHeader + i * d::material::kNode;
				const unsigned nodeId = d::R32(spec), type = d::R32(spec + 4);
				auto foundNode = h.nodes.find(nodeId);
				if (foundNode == h.nodes.end() || !MaterialTypeMatches(foundNode->second, type))
					return fail("native material node", id);
				for (unsigned socket = 1; socket <= d::material::ParameterCount(type); ++socket)
				{
					const auto value = MaterialValue(expected, id, structure, nodeId, socket);
					unsigned char actual[12];
					GetMaterialValue(foundNode->second, type, socket, actual);
					for (unsigned offset = 0; offset < value.size() - d::material::kValueHeader; offset += 4)
						if (!closeEnough(d::RF(actual + offset), d::RF(value.data() + d::material::kValueHeader + offset)))
							return fail("native material socket", id);
					hash = d::Hash(value.data(), unsigned(value.size()), hash);
				}
				// Validate every actual input, including unexpected extra links.
				for (auto *input : foundNode->second->inputs)
				{
					ccl::ShaderOutput *wanted = nullptr;
					const unsigned firstLink = d::material::kHeader + d::R32(p + 4) * d::material::kNode;
					for (unsigned j = 0; j < d::R32(p + 8); ++j)
					{
						const auto *link = p + firstLink + j * d::material::kLink;
						if (d::R32(link + 8) == nodeId && input->name() == ccl::ustring(d::material::InputName(type, d::R32(link + 12))))
							wanted = h.nodes.at(d::R32(link))->output(d::material::OutputName(d::material::TypeOf(p, d::R32(link))));
					}
					if (input->link != wanted) return fail("native material connection", id);
				}
			}
			const unsigned surface = d::R32(p + 12);
			if (h.editable->output()->input("Surface")->link != h.nodes.at(surface)->output(d::material::OutputName(d::material::TypeOf(p, surface))) ||
					h.editable->output()->input("Volume")->link || h.editable->output()->input("Displacement")->link ||
					h.submittedHash != hash)
				return fail("submitted material/surface", id);
		}
		for (d::U64 id : lightIds)
		{
			auto found = lights.find(id);
			if (found == lights.end())
				return fail("light missing", id);
			const auto& h = found->second;
			const unsigned type = d::R32(Data(expected, d::Light, id, 4));
			const auto position = Vec(Data(expected, d::Light, id, 1));
			ccl::Transform wanted = ccl::transform_translate(position);
			if (type)
			{
				const auto u = Vec(Data(expected, d::Light, id, 5)), v = Vec(Data(expected, d::Light, id, 6)),
									 n = Vec(Data(expected, d::Light, id, 7));
				wanted = ccl::make_transform(
					u.x, v.x, -n.x, position.x, u.y, v.y, -n.y, position.y, u.z, v.z, -n.z, position.z);
			}
			const unsigned visible = d::R32(Data(expected, d::Light, id, 11))
																 ? ccl::PATH_RAY_VISIBILITY_ALL
																 : ccl::PATH_RAY_VISIBILITY_ALL & ~ccl::PATH_RAY_VISIBILITY_CAMERA;
			if (h.object->get_tfm() != wanted || h.object->get_visibility() != visible ||
					h.object->get_geometry() != h.light)
				return fail("light transform/visibility", id);
			if (h.type != type || !vectorNear(h.light->get_strength(), Data(expected, d::Light, id, 2)))
				return fail("light type/strength", id);
			if (!type && !closeEnough(static_cast<ccl::PointLight *>(h.light)->get_radius(),
																d::RF(Data(expected, d::Light, id, 3))))
				return fail("light radius", id);
			if (type)
			{
				const auto *area = static_cast<ccl::AreaLight *>(h.light);
				if (!closeEnough(area->get_sizeu(), d::RF(Data(expected, d::Light, id, 8))) ||
						!closeEnough(area->get_sizev(), d::RF(Data(expected, d::Light, id, 9))) ||
						!closeEnough(area->get_spread(), d::RF(Data(expected, d::Light, id, 10))) ||
						area->get_ellipse() != (type == 2))
					return fail("area parameters", id);
			}
		}
		return true;
	}
};
}
