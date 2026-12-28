// SPDX-License-Identifier: GPL-3.0-or-later
// Reuses scene_builder's attributed Blender/Cycles node and corner-normal paths.
// Entity map, parameter dispatch, ranges and native validation are Cinecycles glue.
// Graph clone/connect follows Cycles scene/shader_graph.cpp::copy_nodes.
// SPDX-FileCopyrightText: 2011-2022 Blender Foundation (that adapter), Apache-2.0.
#pragma once
#include "shared/scene_delta_model.h"
#include "worker/scene_builder.h"
#include "shared/object_settings.h"
#include "worker/extra_passes.h"
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include "util/colorspace.h"
#include <iostream>
#include <array>
#include <tuple>
#include <utility>
#include <functional>
#include <sstream>
#include "shared/worker_diagnostics.h"
#include "worker/diagnostic_image_loader.h"
#include "scene/pointcloud.h"
#include "scene/hair.h"
#include "scene/volume.h"
#include "scene/image.h"
#include "scene/image_vdb.h"
#if defined(WITH_OPENVDB) && defined(WITH_NANOVDB)
#include <openvdb/openvdb.h>
#include <nanovdb/HostBuffer.h>
#include <nanovdb/tools/NanoToOpenVDB.h>
#endif
#include <cstring>
#include "scene/background.h"
#include "util/path.h"
#include <cstdio>

namespace cinecycles::worker
{
namespace d = cinecycles::delta;
// Stable Surface/Binding identity only. UV source, flags and SRT are versions,
// never historical cache keys. Every variant shares the ready ImageManager.
// Orthographic viewplanes are in world units: the unit viewplane times Camera field 8 ortho scale.
inline float CameraViewplaneScale(const d::Model& model)
{
 const auto *projection=model.Get(d::Camera,1,3);const auto *lens=model.Get(d::Camera,1,d::camera_lens::kLensField);
 return projection&&lens&&d::R32(projection->data())==d::camera_lens::Orthographic?d::RF(lens->data()):1.0f;
}
inline void ApplyCameraViewplane(ccl::Camera& camera,const d::Model& model)
{
 const float scale=CameraViewplaneScale(model);
 if(const auto *field=model.Get(d::Camera,1,4))
 {
  const auto *p=field->data();camera.set_viewplane_left(d::RF(p)*scale);camera.set_viewplane_right(d::RF(p+4)*scale);
  camera.set_viewplane_bottom(d::RF(p+8)*scale);camera.set_viewplane_top(d::RF(p+12)*scale);
 }
 else if(scale!=1.0f)
 {
  camera.set_viewplane_left(camera.get_viewplane_left()*scale);camera.set_viewplane_right(camera.get_viewplane_right()*scale);
  camera.set_viewplane_bottom(camera.get_viewplane_bottom()*scale);camera.set_viewplane_top(camera.get_viewplane_top()*scale);
 }
}
// Camera field 3 projection + field 8 lens (fisheye, panorama ranges, clipping). Absent lens = Cycles defaults.
inline void ApplyCameraLens(ccl::Camera& camera,const d::Model& model)
{
 namespace l=d::camera_lens;
 const auto *type=model.Get(d::Camera,1,3);
 const unsigned projection=type?d::R32(type->data()):0u;
 const auto *field=model.Get(d::Camera,1,l::kLensField);
 switch(projection)
 {
  case l::Perspective:camera.set_camera_type(ccl::CAMERA_PERSPECTIVE);break;
  case l::Orthographic:camera.set_camera_type(ccl::CAMERA_ORTHOGRAPHIC);break;
  default:
   camera.set_camera_type(ccl::CAMERA_PANORAMA);
   camera.set_panorama_type(projection==l::FisheyeEquidistant?ccl::PANORAMA_FISHEYE_EQUIDISTANT:projection==l::FisheyeEquisolid?ccl::PANORAMA_FISHEYE_EQUISOLID:
    projection==l::MirrorBall?ccl::PANORAMA_MIRRORBALL:projection==l::Cylindrical?ccl::PANORAMA_CENTRAL_CYLINDRICAL:ccl::PANORAMA_EQUIRECTANGULAR);
 }
 if(!field){camera.set_nearclip(1e-5f);camera.set_farclip(1e5f);return;}
 const auto *p=field->data();
 camera.set_fisheye_fov(d::RF(p+4));camera.set_fisheye_lens(d::RF(p+8));
 camera.set_latitude_min(d::RF(p+12));camera.set_latitude_max(d::RF(p+16));
 camera.set_longitude_min(d::RF(p+20));camera.set_longitude_max(d::RF(p+24));
 // Central cylindrical: U = longitude (rad), V = height on the unit cylinder = tan(latitude).
 camera.set_central_cylindrical_range_u_min(d::RF(p+20));camera.set_central_cylindrical_range_u_max(d::RF(p+24));
 camera.set_central_cylindrical_range_v_min(std::tan(d::RF(p+12)));camera.set_central_cylindrical_range_v_max(std::tan(d::RF(p+16)));
 camera.set_nearclip(d::RF(p+28));camera.set_farclip(d::RF(p+32));
}
// Field 2 FOV; Final shutter FOV motion (field 9 pre/post) for zoom blur, else constant.
inline void ApplyCameraFov(ccl::Camera& camera,const d::Model& model)
{
 const auto *base=model.Get(d::Camera,1,2);if(!base)return;
 const float fov=d::RF(base->data());
 camera.set_fov(fov);
 const auto *motion=model.Get(d::Camera,1,d::camera_lens::kFovMotionField);
 camera.set_fov_pre(motion?d::RF(motion->data()):fov);camera.set_fov_post(motion?d::RF(motion->data()+4):fov);
 camera.set_use_perspective_motion(motion!=nullptr); // Blender: perspective motion only when the FOV moves
}
using ImageVariantKey = std::tuple<d::U64, d::U64>;
using BindingUvTransform = std::array<float, 4>;
inline BindingUvTransform IdentityUvTransform() { return { 0, 0, 1, 1 }; }
struct ImageVariant
{
	ccl::Shader *shader = nullptr;
	d::U64 generation = 0, uvLayout = 0, metadataHash = 0;
	unsigned uv = 0, flags = 0;
	BindingUvTransform uvTransform = IdentityUvTransform();
	bool live = false, diagnosticActive = false;
	unsigned diagnosticFlags = 0;
	std::string diagnosticUv, diagnosticDetail;
};
struct ShaderHandle
{
	ccl::Shader *shader = nullptr;
	// Cycles finalizes/optimizes the submitted graph. Retain a separate editable
	// graph; never keep pointers into that optimized, possibly folded graph.
	ccl::unique_ptr<ccl::ShaderGraph> editable;
	std::map<unsigned, ccl::ShaderNode *> nodes;
	d::Bytes structure;
	d::U64 submittedHash = 0, generation = 0;
	bool hasBindings = false;
	std::map<ImageVariantKey, ImageVariant> variants;
};
struct ObjectHandle
{
	d::U64 id = 0;
	ccl::Mesh *mesh = nullptr;
	ccl::Object *object = nullptr;
	std::vector<d::U64> slots;
	std::vector<d::U64> assignmentSlots;
	d::Value bindingMetadata;
	std::vector<ccl::ustring> uvAttributes;
	std::vector<ccl::ustring> vertexAttributes; // Mesh field 8 names (+ default colour alias)
	std::map<std::string, unsigned> uvNames;
	d::U64 uvLayout = 0;
	std::vector<d::U64> shaderGenerations;
	std::vector<ImageVariant *> imageVariants; // Stable own map entries, not render-graph pointers.
	bool displaced = false; // G3: Cycles wrote true displacement into positions/corner normals.
	bool shared = false; // G1: mesh belongs to the owner handle (Object field 10); never deleted here.
	bool subdivided = false; // G3b: built as Cycles subdivision faces from Mesh field 7.
	d::U64 source = 0;
	std::vector<ccl::Object *> copies; // Object field 11: more placements of the same mesh.
};
struct LampHandle
{
	ccl::Light *light = nullptr;
	ccl::Object *object = nullptr;
	unsigned type = 99;
 ccl::Shader *shader=nullptr;
 ccl::unique_ptr<ccl::ShaderGraph> editable;
 ccl::ImageTextureNode *image=nullptr;
 ccl::IESLightNode *ies=nullptr;
 bool portal=false; // Cycles portal actually set (see PortalActive).
 ccl::AreaLight *glow=nullptr; ccl::Object *glowObject=nullptr; ccl::Shader *glowShader=nullptr; // PortalEmits
 d::U64 glowWorld=0; // worldHash the glow shader was built from
};
struct DomeNodes
{
 ccl::EnvironmentTextureNode *image=nullptr;
 ccl::SkyTextureNode *sky=nullptr; // RS Sun & Sky: Cycles Sky Texture instead of an image.
 ccl::VectorMathNode *tint=nullptr;
 ccl::VectorMathNode *basis[3]{};
 ccl::BackgroundNode *background=nullptr;
 ccl::MathNode *cameraMask=nullptr;
};
struct DeltaScene
{
    using DiagnosticSink=std::function<void(unsigned,unsigned,d::U64,d::U64,d::U64,unsigned,unsigned,unsigned,const std::string&)>;
    DiagnosticSink diagnostic;
    void Observe(unsigned kind,unsigned state,d::U64 object,d::U64 material,d::U64 binding,
        unsigned parameter,unsigned flags,unsigned uv,const std::string& text)
    {if(diagnostic)diagnostic(kind,state,object,material,binding,parameter,flags,uv,text);}

	std::map<d::U64, ShaderHandle> materials;
	std::map<d::U64, ObjectHandle> objects;
	std::map<d::U64, LampHandle> lights;
	std::map<d::U64, ccl::PointCloud *> pointclouds;
	std::map<d::U64, ccl::Object *> particleObjects;
		ccl::Shader *clay = nullptr;
		ccl::Shader *lampShader = nullptr;
 ccl::Shader *worldShader=nullptr;
 ccl::BackgroundLight *worldLight=nullptr;
 ccl::Object *worldObject=nullptr;
 ccl::unique_ptr<ccl::ShaderGraph> worldEditable;
 std::map<d::U64,DomeNodes> domes;
 d::U64 worldHash=0;
		d::U64 meshUploads = 0, transformUpdates = 0, materialUpdates = 0, lightUpdates = 0, uvUploads = 0, pointcloudUploads = 0, instanceBinds = 0;
	d::U64 materialStructures = 0, materialSocketUpdates = 0;
	d::U64 objectPropertyUpdates = 0, subdivisionBuilds = 0;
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
		h.uvNames.clear();
		h.uvLayout = 14695981039346656037ull;
		if (bytes)
		{
			const auto *p = bytes->data();
			const unsigned faces = d::R32(p + 4);
			unsigned cursor = d::kUvHeader;
			for (unsigned map = 0; map < d::R32(p + 16); ++map)
			{
				const unsigned ordinal = d::R32(p + cursor), nameBytes = d::R32(p + cursor + 4);
				const std::string authored(reinterpret_cast<const char *>(p + cursor + 8), nameBytes);
				h.uvLayout = d::Hash(p + cursor, 8 + nameBytes, h.uvLayout);
				if (!authored.empty() && !h.uvNames.emplace(authored, ordinal).second)
					h.uvNames[authored] = d::binding::kNoUv; // Ambiguous names are never guessed.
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
	// Color Attribute with an empty name reads the mesh's first Vertex Color tag.
	static ccl::ustring DefaultColorAttribute() { return ccl::ustring(d::kDefaultColorAttribute); }
	void VertexAttributes(ccl::Scene& scene, ObjectHandle& h, const d::Bytes *bytes)
	{
		for (const auto& name : h.vertexAttributes)
		{
			h.mesh->attributes.remove(name);
			h.mesh->subd_attributes.remove(name);
		}
		h.vertexAttributes.clear();
		if (bytes)
		{
			const auto *p = bytes->data();
			const unsigned corners = d::R32(p + 4) * 3;
			unsigned cursor = d::kAttributeHeader;
			bool defaultColor = false;
			for (unsigned a = 0; a < d::R32(p + 16); ++a)
			{
				const unsigned kind = d::R32(p + cursor), nameBytes = d::R32(p + cursor + 4), components = d::AttributeComponents(kind);
				const std::string authored(reinterpret_cast<const char *>(p + cursor + 8), nameBytes);
				cursor += 8 + nameBytes;
				const auto add = [&](ccl::ustring name)
				{
					if (kind == d::AttributeColor)
					{
						auto *attr = h.mesh->attributes.add(name, ccl::TypeRGBA, ccl::ATTR_ELEMENT_CORNER);
						auto *data = attr->data_for_write<ccl::float4>();
						for (unsigned c = 0; c < corners; ++c)
							data[c] = ccl::make_float4(d::RF(p + cursor + c * 16), d::RF(p + cursor + c * 16 + 4), d::RF(p + cursor + c * 16 + 8), d::RF(p + cursor + c * 16 + 12));
						attr->modified = true;
					}
					else
					{
						auto *attr = h.mesh->attributes.add(name, ccl::TypeFloat, ccl::ATTR_ELEMENT_CORNER);
						auto *data = attr->data_for_write<float>();
						for (unsigned c = 0; c < corners; ++c) data[c] = d::RF(p + cursor + c * 4);
						attr->modified = true;
					}
					h.vertexAttributes.push_back(name);
				};
				add(ccl::ustring(authored));
				if (kind == d::AttributeColor && !defaultColor) { add(DefaultColorAttribute()); defaultColor = true; }
				cursor += corners * components * 4;
			}
		}
		h.mesh->tag_update(&scene, false);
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
	// Motion samples (shared/motion_wire.h): N matrices in Cycles motion_time order, or empty.
	static ccl::array<ccl::Transform> MotionTfm(const d::Model& m, unsigned kind, d::U64 id, unsigned field,
		const ccl::Transform& post = ccl::transform_identity())
	{
		ccl::array<ccl::Transform> motion;
		const auto *v = m.Get(kind, id, field);
		if (!v || !cinecycles::motion::ValidTransforms(v->data(), unsigned(v->size()))) return motion;
		const unsigned samples = unsigned(v->size()) / 48;
		motion.resize(samples);
		for (unsigned k = 0; k < samples; ++k) motion[k] = Tfm(v->data() + k * 48) * post;
		return motion;
	}
	// Mesh field 4: per-sample point positions -> Cycles position motion steps (centre = step 0).
	static void ApplyDeformation(ccl::Scene& scene, ccl::Mesh& mesh, const d::Model& m, d::U64 id, unsigned points)
	{
		const auto *v = m.Get(d::Mesh, id, cinecycles::motion::kMeshField);
		ccl::Attribute *position = mesh.attributes.find(ccl::ATTR_STD_POSITION);
		const bool valid = v && position && cinecycles::motion::ValidMesh(v->data(), unsigned(v->size())) &&
			d::R32(v->data() + 8) == points;
		if (!valid)
		{
			if (position && position->has_motion()) { position->remove_motion(); mesh.tag_update(&scene, true); }
			mesh.set_use_motion_blur(false);
			return;
		}
		const unsigned samples = d::R32(v->data() + 4), centre = samples / 2;
		mesh.set_motion_steps(samples);
		mesh.set_use_motion_blur(true);
		position->add_motion(&mesh);
		for (unsigned k = 0, step = 1; k < samples; ++k)
		{
			if (k == centre) continue;
			auto *dst = position->data_for_write<ccl::packed_float3>(int(step++));
			const unsigned char *src = v->data() + cinecycles::motion::kHeader + size_t(k) * points * 12;
			for (unsigned i = 0; i < points; ++i) dst[i] = Vec(src + size_t(i) * 12);
		}
		position->modified = true;
		mesh.tag_update(&scene, true);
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
        return RayVisibility(ObjectWord(m, id, 3, object_settings::All));
    }
    static unsigned RayVisibility(unsigned portable)
    {
        unsigned visibility = ccl::PATH_RAY_VISIBILITY_OBJECT_ALL;
		// Adapt Blender object_ray_visibility; never serialize engine enum bits.
		const unsigned native[] = { ccl::PATH_RAY_VISIBILITY_CAMERA, ccl::PATH_RAY_VISIBILITY_DIFFUSE,
			ccl::PATH_RAY_VISIBILITY_GLOSSY, ccl::PATH_RAY_VISIBILITY_TRANSMIT,
			ccl::PATH_RAY_VISIBILITY_VOLUME_SCATTER, ccl::PATH_RAY_VISIBILITY_SHADOW };
		for (unsigned i = 0; i < 6; ++i) if (!(portable & (1u << i))) visibility &= ~native[i];
		return visibility; // OBJECT_ALL keeps Cycles' separate Raycast flag; PATH_RAY_VISIBILITY_ALL lacks it.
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
  {
   if (const auto *v=model.Get(d::Material,id,d::material::Field(node,socket))) return *v;
   if (d::R32(graph.data())==5 && d::material::TypeOf(graph.data(),node)==d::material::Principled && socket>=10)
   { unsigned char v[28];const unsigned n=d::material::ExtendedDefault(socket,v,d::R64(graph.data()+16));return d::Bytes(v,v+n); }
   throw std::runtime_error("Incomplete material socket");
  }
		unsigned char legacy[52], value[28];
		std::memcpy(legacy, Data(model, d::Material, id, 1), 4);
		std::memcpy(legacy + 4, Data(model, d::Material, id, 2), 12);
		std::memcpy(legacy + 16, Data(model, d::Material, id, 3), 12);
		for (unsigned f = 4; f <= 9; ++f) std::memcpy(legacy + 28 + (f - 4) * 4, Data(model, d::Material, id, f), 4);
		const unsigned size = d::material::LegacyParameter(legacy, node, socket, value, d::R64(graph.data() + 16));
		return d::Bytes(value, value + size);
	}
#include "material_nodes_ext_worker.inc"
	static ccl::ShaderNode *CreateMaterialNode(ccl::ShaderGraph& graph, unsigned type)
	{
        if(d::material::IsNewNode(type))return CreateExtraMaterialNode(graph,type);
		switch (type)
		{
			case d::material::Principled: return graph.create_node<ccl::PrincipledBsdfNode>();
			case d::material::Diffuse: return graph.create_node<ccl::DiffuseBsdfNode>();
			case d::material::Emission: return graph.create_node<ccl::EmissionNode>();
			case d::material::AddClosure: return graph.create_node<ccl::AddClosureNode>();
			case d::material::Color: return graph.create_node<ccl::ColorNode>();
			case d::material::Value: return graph.create_node<ccl::ValueNode>();
			case d::material::ImageTexture: return graph.create_node<ccl::ImageTextureNode>();
			case d::material::RgbToBw: return graph.create_node<ccl::RGBToBWNode>();
			case d::material::RgbSplit: return graph.create_node<ccl::SeparateColorNode>();
			case d::material::ColorAdjust:
			{
				auto *node = graph.create_node<ccl::VectorMathNode>();
				node->set_math_type(ccl::NODE_VECTOR_MATH_MULTIPLY_ADD); return node;
			}
			case d::material::Mapping: return graph.create_node<ccl::MappingNode>();
			case d::material::UvMap: return graph.create_node<ccl::AttributeNode>();
			case d::material::NormalMap: return graph.create_node<ccl::NormalMapNode>();
			case d::material::Bump: return graph.create_node<ccl::BumpNode>();
			case d::material::MixColor:
			{
				auto *node = graph.create_node<ccl::MixNode>();
				node->set_mix_type(ccl::NODE_MIX_BLEND); node->set_use_clamp(false); return node;
			}
			case d::material::MaskMultiply:
			{
				auto *node = graph.create_node<ccl::MathNode>();
				node->set_math_type(ccl::NODE_MATH_MULTIPLY); node->set_use_clamp(false); return node;
			}
			case d::material::MixClosure: return graph.create_node<ccl::MixClosureNode>();
			case d::material::Transparent: return graph.create_node<ccl::TransparentBsdfNode>();
			case d::material::ParticleColor:
			case d::material::ParticleAlpha: return graph.create_node<ccl::AttributeNode>();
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
			graph.connect(nodes.at(from)->output(d::material::OutputName(d::material::TypeOf(p, from), d::R32(link + 4))),
					nodes.at(to)->input(d::material::InputName(d::material::TypeOf(p, to), socket)));
		}
		const unsigned surface = d::R32(p + 12);
		graph.connect(nodes.at(surface)->output(d::material::OutputName(d::material::TypeOf(p, surface))),
				graph.output()->input("Surface"));
		// MaterialNodes=12: the validated single DisplacementOutput root; Shader method Bump/True/Both.
		if (const unsigned displacement = d::material::DisplacementRoot(p))
			graph.connect(nodes.at(displacement)->output(d::material::OutputName(d::material::DisplacementOutput)), graph.output()->input("Displacement"));
		// MaterialNodes=6: the validated single VolumeOutput root (AddClosure, Closure1 only).
		if (const unsigned volume = d::material::VolumeRoot(p))
			graph.connect(nodes.at(volume)->output("Closure"), graph.output()->input("Volume"));
	}
	static void SetMaterialValue(ccl::ShaderNode *node, unsigned type, unsigned socket, const unsigned char *p)
	{
        if(type==d::material::ColorRamp && socket==2){SetRampTable(node,p);return;}
        if(type==d::material::ImageTextureProjected) {
            auto *image=static_cast<ccl::ImageTextureNode*>(node);
            if(socket==1)image->set_filename(ccl::ustring(reinterpret_cast<const char*>(p)));
            else if(socket==2){const unsigned v=d::R32(p);image->set_colorspace(v==0?ccl::u_colorspace_auto:(v==1?ccl::u_colorspace_scene_linear_srgb:(v==2?ccl::u_colorspace_data:(v==4?ccl::ustring("ACEScg"):ccl::u_colorspace_scene_linear))));}
            else if(socket==3){const ccl::InterpolationType v[]={ccl::INTERPOLATION_CLOSEST,ccl::INTERPOLATION_LINEAR,ccl::INTERPOLATION_CUBIC,ccl::INTERPOLATION_SMART};image->set_interpolation(v[d::R32(p)]);}
            else if(socket==4){const ccl::ExtensionType v[]={ccl::EXTENSION_REPEAT,ccl::EXTENSION_EXTEND,ccl::EXTENSION_CLIP,ccl::EXTENSION_MIRROR};image->set_extension(v[d::R32(p)]);}
            else if(socket==5){const ccl::ImageAlphaType v[]={ccl::IMAGE_ALPHA_AUTO,ccl::IMAGE_ALPHA_UNASSOCIATED,ccl::IMAGE_ALPHA_ASSOCIATED,ccl::IMAGE_ALPHA_CHANNEL_PACKED,ccl::IMAGE_ALPHA_IGNORE};image->set_alpha_type(v[d::R32(p)]);}
            else if(socket==6){const ccl::NodeImageProjection v[]={ccl::NODE_IMAGE_PROJ_FLAT,ccl::NODE_IMAGE_PROJ_BOX,ccl::NODE_IMAGE_PROJ_SPHERE,ccl::NODE_IMAGE_PROJ_TUBE};image->set_projection(v[d::R32(p)]);}
            else if(socket==7)image->set_projection_blend(d::RF(p));
            return;
        }
        if(type==d::material::VertexAttribute || type==d::material::ColorAttribute) {
            // Mesh field 8 attribute names; an empty name (Attribute or Color Attribute) reads the first Vertex Color tag.
            const std::string name(reinterpret_cast<const char*>(p));
            static_cast<ccl::AttributeNode*>(node)->set_attribute(ccl::ustring(name.empty() ? d::kDefaultColorAttribute : name));
            return;
        }
        if(d::material::IsNewNode(type) && d::material::ParameterType(type,socket)==d::material::Word){SetExtraWord(node,type,socket,d::R32(p));return;}
        if(d::material::IsNewNode(type) && SetExtraProperty(node,type,socket,d::RF(p)))return;
		if (d::material::IsImageTexture(type))
		{
			auto *image = static_cast<ccl::ImageTextureNode *>(node);
			if (socket == 1) image->set_filename(ccl::ustring(reinterpret_cast<const char *>(p)));
			else
			{
				const unsigned v = d::R32(p);
				if (socket == 2) image->set_colorspace(v == 0 ? ccl::u_colorspace_auto : (v == 1 ? ccl::u_colorspace_scene_linear_srgb : (v == 2 ? ccl::u_colorspace_data : (v == 4 ? ccl::ustring("ACEScg") : ccl::u_colorspace_scene_linear))));
				else if (socket == 3)
				{
					const ccl::InterpolationType types[] = { ccl::INTERPOLATION_CLOSEST, ccl::INTERPOLATION_LINEAR, ccl::INTERPOLATION_CUBIC, ccl::INTERPOLATION_SMART };
					image->set_interpolation(types[v]);
				}
				else if (socket == 4)
				{
					const ccl::ExtensionType types[] = { ccl::EXTENSION_REPEAT, ccl::EXTENSION_EXTEND, ccl::EXTENSION_CLIP, ccl::EXTENSION_MIRROR };
					image->set_extension(types[v]);
				}
				else if (socket == 5)
				{
					const ccl::ImageAlphaType types[] = { ccl::IMAGE_ALPHA_AUTO, ccl::IMAGE_ALPHA_UNASSOCIATED, ccl::IMAGE_ALPHA_ASSOCIATED, ccl::IMAGE_ALPHA_CHANNEL_PACKED, ccl::IMAGE_ALPHA_IGNORE };
					image->set_alpha_type(types[v]);
				}
			}
			return;
		}
		if (type == d::material::UvMap)
		{ static_cast<ccl::AttributeNode *>(node)->set_attribute(ccl::ustring(reinterpret_cast<const char *>(p))); return; }
		if ((type == d::material::ParticleColor || type == d::material::ParticleAlpha) && socket == 1)
		{ static_cast<ccl::AttributeNode *>(node)->set_attribute(ccl::ustring(reinterpret_cast<const char *>(p))); return; }
		if (type == d::material::NormalMap)
		{
			auto *normal = static_cast<ccl::NormalMapNode *>(node);
			if (socket == 2) { const ccl::NodeNormalMapSpace spaces[] = { ccl::NODE_NORMAL_MAP_TANGENT, ccl::NODE_NORMAL_MAP_OBJECT, ccl::NODE_NORMAL_MAP_WORLD }; normal->set_space(spaces[d::R32(p)]); return; }
			if (socket == 3) { normal->set_attribute(ccl::ustring(reinterpret_cast<const char *>(p))); return; }
			if (socket == 4) { normal->set_convention(d::R32(p) ? ccl::NODE_NORMAL_MAP_CONVENTION_DIRECTX : ccl::NODE_NORMAL_MAP_CONVENTION_OPENGL); return; }
		}
		if (type == d::material::Bump && socket == 3)
		{ static_cast<ccl::BumpNode *>(node)->set_invert(d::R32(p) != 0); return; }
		if (type == d::material::Color) static_cast<ccl::ColorNode *>(node)->set_value(Vec(p));
		else if (type == d::material::Value) static_cast<ccl::ValueNode *>(node)->set_value(d::RF(p));
		else
		{
			auto *input = node->input(d::material::ParameterName(type, socket));
			if (!input) throw std::runtime_error("Pinned Cycles material socket missing");
			if (d::material::ParameterType(type, socket) == d::material::Color3 || d::material::ParameterType(type, socket) == d::material::Vector3) input->set(Vec(p));
			else input->set(d::RF(p));
		}
	}
	static d::Bytes GetMaterialValue(ccl::ShaderNode *node, unsigned type, unsigned socket)
	{
        if(type==d::material::ColorRamp && socket==2)return GetRampTable(node);
        if(type==d::material::ImageTextureProjected) {
            const auto *image=static_cast<const ccl::ImageTextureNode*>(node);
            if(socket==1){const auto text=image->get_filename().string();return d::Bytes(text.c_str(),text.c_str()+text.size()+1);}
            unsigned value=0;
            if(socket==2){const auto cs=image->get_colorspace();if(cs==ccl::u_colorspace_auto)value=0;else if(cs==ccl::u_colorspace_scene_linear_srgb)value=1;else if(cs==ccl::u_colorspace_data)value=2;else if(cs==ccl::u_colorspace_scene_linear)value=3;else if(cs==ccl::ustring("ACEScg"))value=4;else throw std::runtime_error("Unexpected native image color space");}
            else if(socket==3){const ccl::InterpolationType v[]={ccl::INTERPOLATION_CLOSEST,ccl::INTERPOLATION_LINEAR,ccl::INTERPOLATION_CUBIC,ccl::INTERPOLATION_SMART};while(value<4&&v[value]!=image->get_interpolation())++value;}
            else if(socket==4){const ccl::ExtensionType v[]={ccl::EXTENSION_REPEAT,ccl::EXTENSION_EXTEND,ccl::EXTENSION_CLIP,ccl::EXTENSION_MIRROR};while(value<4&&v[value]!=image->get_extension())++value;}
            else if(socket==5){const ccl::ImageAlphaType v[]={ccl::IMAGE_ALPHA_AUTO,ccl::IMAGE_ALPHA_UNASSOCIATED,ccl::IMAGE_ALPHA_ASSOCIATED,ccl::IMAGE_ALPHA_CHANNEL_PACKED,ccl::IMAGE_ALPHA_IGNORE};while(value<5&&v[value]!=image->get_alpha_type())++value;}
            else if(socket==6){const ccl::NodeImageProjection v[]={ccl::NODE_IMAGE_PROJ_FLAT,ccl::NODE_IMAGE_PROJ_BOX,ccl::NODE_IMAGE_PROJ_SPHERE,ccl::NODE_IMAGE_PROJ_TUBE};while(value<4&&v[value]!=image->get_projection())++value;}
            else if(socket==7){d::Bytes bytes(4);d::WF(bytes.data(),image->get_projection_blend());return bytes;}
            if(value>=(socket==2?5u:(socket==5?5u:4u)))throw std::runtime_error("Unexpected native image option");
            d::Bytes bytes(4);d::W32(bytes.data(),value);return bytes;
        }
        if(type==d::material::VertexAttribute || type==d::material::ColorAttribute) {
            std::string text=static_cast<const ccl::AttributeNode*>(node)->get_attribute().string();
            if(text==d::kDefaultColorAttribute)text.clear();
            return d::Bytes(text.c_str(),text.c_str()+text.size()+1);
        }
        if(d::material::IsNewNode(type) && d::material::ParameterType(type,socket)==d::material::Word){d::Bytes bytes(4);d::W32(bytes.data(),GetExtraWord(node,type,socket));return bytes;}
        {float property=0;if(d::material::IsNewNode(type) && GetExtraProperty(node,type,socket,property)){d::Bytes bytes(4);d::WF(bytes.data(),property);return bytes;}}
		if (d::material::IsImageTexture(type))
		{
			const auto *image = static_cast<ccl::ImageTextureNode *>(node);
			if (socket == 1)
			{
				const auto text = image->get_filename().string();
				return d::Bytes(text.c_str(), text.c_str() + text.size() + 1);
			}
			unsigned value = 0;
			if (socket == 2)
			{
				const auto cs = image->get_colorspace();
				if (cs == ccl::u_colorspace_auto) value = 0;
				else if (cs == ccl::u_colorspace_scene_linear_srgb) value = 1;
				else if (cs == ccl::u_colorspace_data) value = 2;
				else if (cs == ccl::u_colorspace_scene_linear) value = 3;
				else if (cs == ccl::ustring("ACEScg")) value = 4;
				else throw std::runtime_error("Unexpected native image color space");
			}
			else if (socket == 3)
			{
				const ccl::InterpolationType types[] = { ccl::INTERPOLATION_CLOSEST, ccl::INTERPOLATION_LINEAR, ccl::INTERPOLATION_CUBIC, ccl::INTERPOLATION_SMART };
				while (value < 4 && types[value] != image->get_interpolation()) ++value;
			}
			else if (socket == 4)
			{
				const ccl::ExtensionType types[] = { ccl::EXTENSION_REPEAT, ccl::EXTENSION_EXTEND, ccl::EXTENSION_CLIP, ccl::EXTENSION_MIRROR };
				while (value < 4 && types[value] != image->get_extension()) ++value;
			}
			else if (socket == 5)
			{
				const ccl::ImageAlphaType types[] = { ccl::IMAGE_ALPHA_AUTO, ccl::IMAGE_ALPHA_UNASSOCIATED, ccl::IMAGE_ALPHA_ASSOCIATED, ccl::IMAGE_ALPHA_CHANNEL_PACKED, ccl::IMAGE_ALPHA_IGNORE };
				while (value < 5 && types[value] != image->get_alpha_type()) ++value;
			}
			d::Bytes bytes(4); d::W32(bytes.data(), value); return bytes;
		}
		if (type == d::material::UvMap || (type == d::material::NormalMap && socket == 3) ||
				(type == d::material::ParticleColor && socket == 1) ||
				(type == d::material::ParticleAlpha && socket == 1))
		{
            const auto name = type == d::material::NormalMap ?
                static_cast<const ccl::NormalMapNode *>(node)->get_attribute() :
                static_cast<const ccl::AttributeNode *>(node)->get_attribute();
			return d::Bytes(name.c_str(), name.c_str() + name.string().size() + 1);
		}
		if (d::material::ParameterType(type, socket) == d::material::Word)
		{
			unsigned v = 0;
			if (type == d::material::NormalMap)
			{
				const auto *normal = static_cast<ccl::NormalMapNode *>(node);
				if (socket == 4) v = normal->get_convention() == ccl::NODE_NORMAL_MAP_CONVENTION_DIRECTX ? 1u : 0u;
				else { const ccl::NodeNormalMapSpace spaces[] = { ccl::NODE_NORMAL_MAP_TANGENT, ccl::NODE_NORMAL_MAP_OBJECT, ccl::NODE_NORMAL_MAP_WORLD }; while (v < 3 && spaces[v] != normal->get_space()) ++v; }
			}
			else v = static_cast<ccl::BumpNode *>(node)->get_invert() ? 1u : 0u;
			d::Bytes bytes(4); d::W32(bytes.data(), v); return bytes;
		}
		const bool vector = d::material::ParameterType(type, socket) == d::material::Color3 || d::material::ParameterType(type, socket) == d::material::Vector3;
		d::Bytes bytes(vector ? 12 : 4);
		auto *p = bytes.data();
		if (vector)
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
		return bytes;
	}
	static bool MaterialTypeMatches(ccl::ShaderNode *node, unsigned type)
	{
        if(d::material::IsNewNode(type))return ExtraMaterialTypeMatches(node,type);
		switch (type)
		{
			case d::material::Principled: return node->type == ccl::PrincipledBsdfNode::get_node_type();
			case d::material::Diffuse: return node->type == ccl::DiffuseBsdfNode::get_node_type();
			case d::material::Emission: return node->type == ccl::EmissionNode::get_node_type();
			case d::material::AddClosure: return node->type == ccl::AddClosureNode::get_node_type();
			case d::material::Color: return node->type == ccl::ColorNode::get_node_type();
			case d::material::Value: return node->type == ccl::ValueNode::get_node_type();
			case d::material::ImageTexture: return node->type == ccl::ImageTextureNode::get_node_type();
			case d::material::RgbToBw: return node->type == ccl::RGBToBWNode::get_node_type();
			case d::material::RgbSplit: return node->type == ccl::SeparateColorNode::get_node_type() && static_cast<ccl::SeparateColorNode *>(node)->get_color_type() == ccl::NODE_COMBSEP_COLOR_RGB;
			case d::material::ColorAdjust: return node->type == ccl::VectorMathNode::get_node_type() && static_cast<ccl::VectorMathNode *>(node)->get_math_type() == ccl::NODE_VECTOR_MATH_MULTIPLY_ADD;
			case d::material::Mapping: return node->type == ccl::MappingNode::get_node_type();
			case d::material::UvMap: return node->type == ccl::AttributeNode::get_node_type();
			case d::material::NormalMap: return node->type == ccl::NormalMapNode::get_node_type();
			case d::material::Bump: return node->type == ccl::BumpNode::get_node_type();
			case d::material::MixColor: return node->type == ccl::MixNode::get_node_type() &&
				static_cast<ccl::MixNode *>(node)->get_mix_type() == ccl::NODE_MIX_BLEND && !static_cast<ccl::MixNode *>(node)->get_use_clamp();
			case d::material::MaskMultiply: return node->type == ccl::MathNode::get_node_type() &&
				static_cast<ccl::MathNode *>(node)->get_math_type() == ccl::NODE_MATH_MULTIPLY && !static_cast<ccl::MathNode *>(node)->get_use_clamp();
			case d::material::MixClosure: return node->type == ccl::MixClosureNode::get_node_type();
			case d::material::Transparent: return node->type == ccl::TransparentBsdfNode::get_node_type();
			case d::material::ParticleColor:
			case d::material::ParticleAlpha: return node->type == ccl::AttributeNode::get_node_type();
			default: return false;
		}
	}
	static unsigned MaterialConvertCount(const d::Bytes& graph, const std::map<unsigned, ccl::ShaderNode *>& nodes)
	{
		unsigned count = 0;
		const auto *p = graph.data();
		const unsigned first = d::material::kHeader + d::R32(p + 4) * d::material::kNode;
		for (unsigned i = 0; i < d::R32(p + 8); ++i)
		{
			const auto *link = p + first + i * d::material::kLink;
			const auto *output = nodes.at(d::R32(link))->output(d::material::OutputName(d::material::TypeOf(p, d::R32(link)), d::R32(link + 4)));
			const auto *input = nodes.at(d::R32(link + 8))->input(d::material::InputName(d::material::TypeOf(p, d::R32(link + 8)), d::R32(link + 12)));
			if (output->type() != input->type()) ++count;
		}
		return count;
	}
	static bool MaterialConnection(const ccl::ShaderInput *input, ccl::ShaderOutput *wanted)
	{
		if (!wanted || wanted->type() == input->type()) return input->link == wanted;
		// ShaderGraph::connect inserts the ready Cycles ConvertNode immediately.
		// Validate that path too, rather than assuming every wire is direct.
		if (!input->link) return false;
		const auto *convert = input->link->parent;
		return convert->shader_node_type() == ccl::NODE_CONVERT && convert->inputs.size() == 1 &&
			convert->outputs.size() == 1 && convert->inputs[0]->link == wanted &&
			convert->inputs[0]->type() == wanted->type() && convert->outputs[0]->type() == input->type();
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
			h.hasBindings = d::material::NeedsBinding(structure.data());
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
		for (const auto& [nodeId, node] : h.nodes)
			if (d::material::IsImageTexture(d::material::TypeOf(structure.data(), nodeId)))
			{
				auto *image = static_cast<ccl::ImageTextureNode *>(node);
				// Keep a ready ImageHandle in the editable model. Clones then share
				// the same manager resource across material recompiles/UV variants.
				// Acquire the new handle before releasing the old one.
				if(diagnostic)
                {
                    // Shared resource reports its file; the material/node is its first consumer,
                    // not a claim that other materials do not use the same ImageManager handle.
                    const auto report=diagnostic;
                    auto loader=ccl::make_unique<DiagnosticImageLoader>(image->get_filename().string(),
                        [report,id,nodeId](unsigned state,const std::string& text)
                        {report(cinecycles::diagnostic::Image,state,0,id,nodeId,1,0,0,"First resource consumer: "+text);});
                    image->handle=scene.image_manager->add_image(std::move(loader),image->image_params(),false);
                }
                else image->handle = scene.image_manager->add_image(image->get_filename().string(), image->image_params());
				std::cerr << "Cyclex ImageTexture material=" << id << " node=" << nodeId << " file=" << image->get_filename().string()
					<< " colorspace=" << (image->get_colorspace().empty() ? "Auto(color): OIIO metadata/bit-depth" : image->get_colorspace().string())
					<< " working=Linear Rec.709 interpolation=" << unsigned(image->get_interpolation()) << " extension=" << unsigned(image->get_extension())
					<< " alpha=" << unsigned(image->get_alpha_type()) << '\n';
			}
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
				const auto actual = GetMaterialValue(node, type, socket);
				if (actual.size() + d::material::kValueHeader != value.size()) throw std::runtime_error("Material clone value size mismatch");
				std::memcpy(value.data() + d::material::kValueHeader, actual.data(), actual.size());
				hash = d::Hash(value.data(), unsigned(value.size()), hash);
			}
		}
		if (!h.shader) h.shader = scene.create_node<ccl::Shader>();
		h.shader->set_graph(std::move(submitted));
		h.shader->set_displacement_method(MaterialDisplacementMethod(h));
		h.shader->tag_update(&scene);
		h.submittedHash = hash;
		++h.generation;
		++materialUpdates;
	}
	// G3: Bump/True/Both from the single DisplacementOutput root; True/Both displace mesh
	// vertices (density: the source mesh, or Cycles adaptive subdivision when enabled).
	template<class Handle> static ccl::DisplacementMethod MaterialDisplacementMethod(const Handle& h)
	{
		if (h.structure.empty()) return ccl::DISPLACE_BUMP;
		const unsigned root = d::material::DisplacementRoot(h.structure.data());
		if (!root || root == ~0u) return ccl::DISPLACE_BUMP;
		const auto found = h.nodes.find(root);
		return found == h.nodes.end() ? ccl::DISPLACE_BUMP : DisplacementMethodOf(found->second);
	}
	static BindingUvTransform UvTransform(const ObjectHandle& object, unsigned slot)
	{
		if (!object.bindingMetadata) return IdentityUvTransform();
		const auto *r = d::binding::Record(object.bindingMetadata->data(), slot) + d::binding::kUvTransformOffset;
		return { d::RF(r), d::RF(r + 4), d::RF(r + 8), d::RF(r + 12) };
	}
	static ImageVariantKey ImageBinding(const ObjectHandle& object, unsigned slot)
	{
		const d::U64 binding = object.bindingMetadata ? d::R64(d::binding::Record(object.bindingMetadata->data(), slot)) : d::U64(slot);
		return { object.id, binding };
	}
	// G3b: a subdivided mesh keeps its UV maps in subd_attributes until Cycles dices it.
	static bool HasUv(const ObjectHandle& object, unsigned uv)
	{
		const ccl::ustring name = UvName(uv);
		return object.mesh->attributes.find(name) || object.mesh->subd_attributes.find(name);
	}
	static std::pair<unsigned, unsigned> BindingUv(const ObjectHandle& object, unsigned slot)
	{
		unsigned uv = 0, flags = 0;
		if (object.bindingMetadata)
		{
			const auto *r = d::binding::Record(object.bindingMetadata->data(), slot);
			uv = d::R32(r + 8); flags = d::R32(r + 16);
		}
		if (uv == d::binding::kNoUv || !HasUv(object, uv)) flags |= d::binding::MissingUv;
		return { uv, flags };
	}
	static std::string UvDiagnosticLabel(const std::string& text)
	{
		// Reuse the negotiated diagnostic UTF-8 validator. Do not cut a name
		// inside a multibyte sequence and invalidate the entire observation.
		size_t length = (std::min)(text.size(), size_t(48));
		while (length && !cinecycles::diagnostic::Utf8(
			reinterpret_cast<const unsigned char *>(text.data()), unsigned(length))) --length;
		return text.substr(0, length) + (length < text.size() ? "..." : "");
	}
	static void DescribeBindingUv(std::ostringstream& detail, const ObjectHandle& object,
		unsigned selected, unsigned flags, const std::string& requested)
	{
		detail << " status=";
		bool separator = false;
		const std::pair<unsigned, const char *> statuses[] = {
			{d::binding::MissingUv, "MissingUv"}, {d::binding::ProjectionPending, "ProjectionPending"},
			{d::binding::ParametersPending, "ParametersPending"}, {d::binding::UnresolvedUv, "UnresolvedUv"},
			{d::binding::UnresolvedAxis, "UnresolvedAxis"} };
		for (const auto& status : statuses)
			if (flags & status.first) { if (separator) detail << '|'; detail << status.second; separator = true; }
		if (!separator) detail << "none";
		detail << " selected_uv_status=" << (selected == d::binding::kNoUv ? "none" :
			(HasUv(object, selected) ? "available" : "attribute_absent"));
		if (!requested.empty())
		{
			const auto found = object.uvNames.find(requested);
			detail << " requested_uv_status=" << (found == object.uvNames.end() ? "name_absent" :
				(found->second == d::binding::kNoUv ? "ambiguous_name" :
					(HasUv(object, found->second) ? "available" : "attribute_absent")));
			if (found != object.uvNames.end()) detail << " requested_uv_ordinal=" << found->second;
		}
		detail << " exported_uv_count=" << object.uvAttributes.size() << " attributes=[";
		unsigned count = 0;
		for (const auto& name : object.uvAttributes)
		{
			if (count == 8) { detail << ",..."; break; }
			if (count++) detail << ',';
			detail << UvDiagnosticLabel(name.string());
		}
		detail << "] authored_names=[";
		count = 0;
		for (const auto& [name, ordinal] : object.uvNames)
		{
			if (count == 8) { detail << ",..."; break; }
			if (count++) detail << ',';
			detail << '\'' << UvDiagnosticLabel(name) << "':";
			if (ordinal == d::binding::kNoUv) detail << "ambiguous";
			else detail << ordinal;
		}
		detail << ']';
	}
	static bool ResolveUv(const ObjectHandle& object, const std::string& name, unsigned fallback, unsigned& uv)
	{
		uv = fallback;
		if (!name.empty()) { auto it = object.uvNames.find(name); if (it == object.uvNames.end()) return false; uv = it->second; }
		return uv != d::binding::kNoUv && HasUv(object, uv);
	}

    static d::U64 BindingMetadataHash(const ObjectHandle& object, unsigned slot)
    {
        return object.bindingMetadata ? d::Hash(d::binding::Record(object.bindingMetadata->data(),slot),d::binding::kRecord) : 0;
    }
#include "projection_nodes.inc"
	// M15: one Material Tag layer built into a shared graph. A stacked layer hands back its material
	// outputs and its coverage (Tile off square x Side) instead of driving the graph output.
	struct LayerGraph
	{
		unsigned flags = 0, missingNode = 0;
		std::string missingName;
		ccl::ShaderOutput *surface = nullptr, *volume = nullptr, *displacement = nullptr, *mask = nullptr;
	};
	static const unsigned char *SlotRecord(const ObjectHandle& object, unsigned slot)
	{
		if (!object.bindingMetadata || slot >= d::R32(object.bindingMetadata->data() + 4) || slot >= object.slots.size()) return nullptr;
		return d::binding::Record(object.bindingMetadata->data(), slot);
	}
	static unsigned UnderSlot(const ObjectHandle& object, unsigned slot)
	{
		const auto *record = SlotRecord(object, slot);
		const unsigned under = record ? d::binding::Under(record) : d::binding::kNoSlot;
		return under < object.slots.size() ? under : d::binding::kNoSlot;
	}
	// A slot is a stack when something is drawn beneath it or its tag covers only part of the face.
	static bool StackedSlot(const ObjectHandle& object, unsigned slot)
	{
		const auto *record = SlotRecord(object, slot);
		return record && (d::binding::Under(record) != d::binding::kNoSlot || (d::binding::LayerFlags(record) & d::binding::kStackLayers));
	}
	// The generation a slot's shader depends on: every material in its stack.
	d::U64 SlotGeneration(const ObjectHandle& object, unsigned slot) const
	{
		d::U64 generation = materials.at(object.slots[slot]).generation;
		if (!StackedSlot(object, slot)) return generation;
		unsigned depth = 0;
		for (unsigned s = UnderSlot(object, slot); s != d::binding::kNoSlot && depth++ < d::binding::kMaxLayers;
				s = UnderSlot(object, s))
			generation = generation * 1099511628211ull + materials.at(object.slots[s]).generation;
		return generation;
	}
	static d::U64 SlotMetadataHash(const ObjectHandle& object, unsigned slot)
	{
		d::U64 hash = BindingMetadataHash(object, slot);
		if (!StackedSlot(object, slot)) return hash;
		unsigned depth = 0;
		for (unsigned s = UnderSlot(object, slot); s != d::binding::kNoSlot && depth++ < d::binding::kMaxLayers;
				s = UnderSlot(object, s))
			hash = hash * 1099511628211ull ^ BindingMetadataHash(object, s);
		return hash;
	}
	LayerGraph BuildLayer(ccl::ShaderGraph& graph, const ShaderHandle& material, const ObjectHandle& object, unsigned slot, bool stacked)
	{
		LayerGraph out;
		const auto [uv, tagFlags] = BindingUv(object, slot);
		const auto uvTransform = UvTransform(object, slot);
		const auto *record = SlotRecord(object, slot);
		const unsigned layer = record ? d::binding::LayerFlags(record) : 0;
		const bool flat = record && ProjectionGraph::Supported(record);
		// A shader projection supplies coordinates without a UVW tag; axis/unsupported tag
		// flags still block only the affected binding.
		const unsigned passthroughFlags = flat ? tagFlags & ~(d::binding::ProjectionPending | d::binding::MissingUv | d::binding::UnresolvedUv) : tagFlags;
		std::map<unsigned, ccl::ShaderNode *> nodes;
		for (const auto& [nodeId, node] : material.nodes) nodes[nodeId] = node->clone(&graph);
		ConnectMaterial(graph, material.structure, nodes);
		unsigned& flags = out.flags;
		flags = tagFlags & d::binding::ParametersPending;
		ProjectionGraph projector(graph);
		bool projectorTried = false;
		const auto project = [&] { if (!projectorTried) { projectorTried = true; projector.Build(record, uvTransform); } return projector.uv; };
		auto passthrough = [&](ccl::ShaderOutput *input) -> ccl::ShaderOutput *
		{
			flags |= passthroughFlags;
			if (!flat) return input;
			if (!project()) { flags |= d::binding::UnresolvedAxis; return input; }
			return projector.uv;
		};
		auto mapPassthrough = [&](ccl::ShaderOutput *input) -> ccl::ShaderOutput *
		{
			input = passthrough(input);
			if (!input || uvTransform == IdentityUvTransform()) return input;
			auto *mapping = graph.create_node<ccl::MappingNode>();
			mapping->set_mapping_type(ccl::NODE_MAPPING_TYPE_POINT);
			mapping->set_scale(ccl::make_float3(uvTransform[2], uvTransform[3], 1));
			mapping->set_location(ccl::make_float3(-uvTransform[0] * uvTransform[2], -uvTransform[1] * uvTransform[3], 0));
			graph.connect(input, mapping->input("Vector"));
			return mapping->output("Vector");
		};
		for (const auto& [nodeId, node] : nodes)
			{
				const unsigned type = d::material::TypeOf(material.structure.data(), nodeId);
				if (type == d::material::UvMap)
				{
					auto *attribute = static_cast<ccl::AttributeNode *>(node);
					const auto name = attribute->get_attribute().string(); unsigned ordinal;
					if (!(flat && name.empty()))
					{
						if (!ResolveUv(object, name, uv, ordinal)) { flags |= d::binding::MissingUv; out.missingName = name; out.missingNode = nodeId; continue; }
						attribute->set_attribute(UvName(ordinal));
					}
					if (name.empty())
					{
						// Capture links before creating Mapping; it adds its own link to this output.
						const auto links = attribute->output("Vector")->links;
						auto *mapped = mapPassthrough(attribute->output("Vector"));
						if (mapped != attribute->output("Vector")) for (auto *input : links) { graph.disconnect(input); graph.connect(mapped, input); }
					}
				}
				else if (d::material::IsImageTexture(type) && !node->input("Vector")->link)
				{
					unsigned ordinal;
					if (!flat && !ResolveUv(object, "", uv, ordinal)) { flags |= d::binding::MissingUv; out.missingName.clear(); out.missingNode = nodeId; continue; }
					auto *attribute = graph.create_node<ccl::AttributeNode>();
					if (!flat) attribute->set_attribute(UvName(ordinal));
					auto *mapped = mapPassthrough(attribute->output("Vector"));
					if (flat)
					{
						// Legacy implicit Image Vector has no Coordinates() V flip.
						auto *imageV = graph.create_node<ccl::MappingNode>();
						imageV->set_mapping_type(ccl::NODE_MAPPING_TYPE_POINT);
						imageV->set_scale(ccl::make_float3(1, -1, 1));
						imageV->set_location(ccl::make_float3(0, 1, 0));
						graph.connect(mapped, imageV->input("Vector")); mapped = imageV->output("Vector");
					}
					graph.connect(mapped, node->input("Vector"));
				}
				else if (type == d::material::NormalMap)
				{
					auto *normal = static_cast<ccl::NormalMapNode *>(node);
					if (normal->get_space() != ccl::NODE_NORMAL_MAP_TANGENT) continue;
					const auto name = normal->get_attribute().string(); unsigned ordinal;
					if (flat && name.empty())
					{
						// A UVW tangent frame is incorrect for projected normal RGB: the
						// projection supplies its own tangent directions.
						flags |= passthroughFlags;
						if (!project()) { flags |= d::binding::UnresolvedAxis; continue; }
						const auto links = normal->output("Normal")->links;
						auto *mapped = projector.Normal(normal);
						for (auto *input : links) { graph.disconnect(input); graph.connect(mapped, input); }
						continue;
					}
					if (!ResolveUv(object, name, uv, ordinal)) { flags |= d::binding::MissingUv; out.missingName = name; out.missingNode = nodeId; continue; }
					if (name.empty()) flags |= tagFlags;
					normal->set_attribute(UvName(ordinal));
				}
			}
		// Seamless: the tag mirrors every other tile, which is the Cycles image extension Mirror.
		if (layer & d::binding::LayerSeamless)
			for (const auto& [nodeId, node] : nodes)
				if (node->type == ccl::ImageTextureNode::get_node_type())
				{
					auto *image = static_cast<ccl::ImageTextureNode *>(node);
					if (image->get_extension() == ccl::EXTENSION_REPEAT) image->set_extension(ccl::EXTENSION_MIRROR);
				}
		if (!stacked) return out;
		auto math = [&](ccl::NodeMathType type, ccl::ShaderOutput *a, float b) -> ccl::ShaderOutput *
		{
			auto *node = graph.create_node<ccl::MathNode>();
			node->set_math_type(type); node->set_value2(b);
			graph.connect(a, node->input("Value1"));
			return node->output("Value");
		};
		auto multiply = [&](ccl::ShaderOutput *a, ccl::ShaderOutput *b) -> ccl::ShaderOutput *
		{
			if (!a) return b;
			auto *node = graph.create_node<ccl::MathNode>();
			node->set_math_type(ccl::NODE_MATH_MULTIPLY);
			graph.connect(a, node->input("Value1")); graph.connect(b, node->input("Value2"));
			return node->output("Value");
		};
		if (layer & d::binding::LayerTileOff)
		{
			// The tag's own coordinates after Offset/Tiles; it covers only their 0..1 square.
			ccl::ShaderOutput *coordinate = nullptr;
			if (flat) { if (project()) coordinate = mapPassthrough(projector.uv); else flags |= d::binding::UnresolvedAxis; }
			else
			{
				unsigned ordinal;
				if (!ResolveUv(object, "", uv, ordinal)) flags |= d::binding::MissingUv;
				else
				{
					auto *attribute = graph.create_node<ccl::AttributeNode>();
					attribute->set_attribute(UvName(ordinal));
					coordinate = mapPassthrough(attribute->output("Vector"));
				}
			}
			if (coordinate)
			{
				auto *split = graph.create_node<ccl::SeparateXYZNode>();
				graph.connect(coordinate, split->input("Vector"));
				for (const char *axis : { "X", "Y" })
				{
					out.mask = multiply(out.mask, math(ccl::NODE_MATH_GREATER_THAN, split->output(axis), 0.0f));
					out.mask = multiply(out.mask, math(ccl::NODE_MATH_LESS_THAN, split->output(axis), 1.0f));
				}
			}
		}
		if (layer & (d::binding::LayerFront | d::binding::LayerBack))
		{
			// Front is the side the polygon normal points to; Cycles reports the other one as Backfacing.
			auto *geometry = graph.create_node<ccl::GeometryNode>();
			ccl::ShaderOutput *side = geometry->output("Backfacing");
			if (layer & d::binding::LayerFront)
			{
				auto *front = graph.create_node<ccl::MathNode>();
				front->set_math_type(ccl::NODE_MATH_SUBTRACT); front->set_value1(1.0f);
				graph.connect(side, front->input("Value2"));
				side = front->output("Value");
			}
			out.mask = multiply(out.mask, side);
		}
		auto *output = graph.output();
		auto take = [&](const char *name) -> ccl::ShaderOutput *
		{
			auto *input = output->input(name);
			ccl::ShaderOutput *link = input ? input->link : nullptr;
			if (link) graph.disconnect(input);
			return link;
		};
		out.surface = take("Surface"); out.volume = take("Volume"); out.displacement = take("Displacement");
		return out;
	}
	// M15: a stack of Material Tags is mixed bottom-up with Cycles Mix Shader by each layer's coverage.
	ccl::DisplacementMethod StackGraph(ccl::ShaderGraph& graph, const ObjectHandle& object, unsigned slot, LayerGraph& top)
	{
		LayerGraph layers[d::binding::kMaxLayers + 1];
		unsigned count = 0;
		ccl::DisplacementMethod method = MaterialDisplacementMethod(materials.at(object.slots[slot]));
		bool methodChosen = false;
		for (unsigned s = slot; s != d::binding::kNoSlot && count <= d::binding::kMaxLayers; s = UnderSlot(object, s))
		{
			const auto& material = materials.at(object.slots[s]);
			layers[count] = BuildLayer(graph, material, object, s, true);
			if (!methodChosen && layers[count].displacement) { method = MaterialDisplacementMethod(material); methodChosen = true; }
			if (layers[count].flags && !top.flags) { top.missingName = layers[count].missingName; top.missingNode = layers[count].missingNode; }
			top.flags |= layers[count].flags;
			++count;
		}
		ccl::ShaderOutput *surface = nullptr, *volume = nullptr, *displacement = nullptr;
		bool covered = false;
		for (unsigned i = count; i-- > 0;)
		{
			const auto& layer = layers[i];
			if (!layer.mask)
			{
				surface = layer.surface; volume = layer.volume; displacement = layer.displacement; covered = true;
				continue;
			}
			if (!covered)
			{
				// Nothing beneath the lowest partial tag: the render default surface shows there.
				auto *fallback = graph.create_node<ccl::DiffuseBsdfNode>();
				fallback->set_color(ccl::make_float3(0.8f, 0.8f, 0.8f));
				surface = fallback->output("BSDF"); covered = true;
			}
			auto mixClosure = [&](ccl::ShaderOutput *below, ccl::ShaderOutput *above) -> ccl::ShaderOutput *
			{
				if (!below && !above) return nullptr;
				auto *mix = graph.create_node<ccl::MixClosureNode>();
				graph.connect(layer.mask, mix->input("Fac"));
				if (below) graph.connect(below, mix->input("Closure1"));
				if (above) graph.connect(above, mix->input("Closure2"));
				return mix->output("Closure");
			};
			surface = mixClosure(surface, layer.surface);
			volume = mixClosure(volume, layer.volume);
			if (displacement || layer.displacement)
			{
				auto *mix = graph.create_node<ccl::MixVectorNode>();
				graph.connect(layer.mask, mix->input("Factor"));
				if (displacement) graph.connect(displacement, mix->input("A"));
				if (layer.displacement) graph.connect(layer.displacement, mix->input("B"));
				displacement = mix->output("Result");
			}
		}
		if (surface) graph.connect(surface, graph.output()->input("Surface"));
		if (volume) graph.connect(volume, graph.output()->input("Volume"));
		if (displacement) graph.connect(displacement, graph.output()->input("Displacement"));
		return method;
	}
	ccl::Shader *BindingShader(ccl::Scene& scene, d::U64 id, const ObjectHandle& object, unsigned slot)
	{
		auto& material = materials.at(id);
		const bool stacked = StackedSlot(object, slot);
		if (!material.hasBindings && !stacked)
		{
			auto previous = material.variants.find(ImageBinding(object, slot));
			if (previous != material.variants.end() && previous->second.diagnosticActive)
			{
				Observe(cinecycles::diagnostic::Binding, cinecycles::diagnostic::Restored, object.id, id,
					std::get<1>(previous->first), 0, 0, 0, "Binding restored; material no longer requires tag coordinates.");
				previous->second.diagnosticActive = false;
				previous->second.diagnosticDetail.clear();
			}
			return material.shader;
		}
		const auto key = ImageBinding(object, slot);
		auto& variant = material.variants[key];
		variant.live = true;
		const auto [uv, tagFlags] = BindingUv(object, slot);
		const auto uvTransform = UvTransform(object, slot);
		const auto metadataHash = SlotMetadataHash(object, slot);
		const auto generation = SlotGeneration(object, slot);
		if (variant.shader && variant.generation == generation && variant.metadataHash == metadataHash && variant.uvTransform == uvTransform && variant.uvLayout == object.uvLayout && variant.uv == uv && variant.flags == tagFlags)
			return variant.shader;
		auto graph = ccl::make_unique<ccl::ShaderGraph>();
		LayerGraph built;
		ccl::DisplacementMethod method = MaterialDisplacementMethod(material);
		if (stacked) method = StackGraph(*graph, object, slot, built);
		else built = BuildLayer(*graph, material, object, slot, false);
		const unsigned flags = built.flags;
		const std::string& missingName = built.missingName;
		const unsigned missingNode = built.missingNode;
		if (flags)
		{
			graph = ccl::make_unique<ccl::ShaderGraph>();
			auto *missing = graph->create_node<ccl::DiffuseBsdfNode>(); missing->set_color(ccl::make_float3(1, 0, 1));
			graph->connect(missing->output("BSDF"), graph->output()->input("Surface"));
		}
		if (flags)
		{
			unsigned projection = 6;
			if (object.bindingMetadata) projection = d::R32(d::binding::Record(object.bindingMetadata->data(), slot) + 12);
			std::ostringstream detail;
			detail << "material=" << id << " object=" << object.id << " binding=" << std::get<1>(key)
				<< " projection=" << projection << " tag_flags=" << tagFlags << " effective_flags=" << flags
				<< " selected_uv_ordinal=" << uv << " requested_uv='" << UvDiagnosticLabel(missingName)
				<< "' coordinate_node=" << missingNode << " coordinate_node_type=" << d::material::TypeOf(material.structure.data(), missingNode)
				<< (stacked ? " tag_stack=yes" : "") << " -> magenta placeholder";
			DescribeBindingUv(detail, object, uv, flags, missingName);
			const auto report = detail.str();
			if (!variant.diagnosticActive || variant.diagnosticFlags != flags ||
				variant.diagnosticUv != missingName || variant.diagnosticDetail != report)
			{
				std::cerr << "Cyclex [X] " << report << '\n';
				Observe(cinecycles::diagnostic::Binding, cinecycles::diagnostic::Warning, object.id, id, std::get<1>(key), 0, flags, uv, report);
				variant.diagnosticDetail = report;
			}
		}
		else if (variant.diagnosticActive)
			Observe(cinecycles::diagnostic::Binding, cinecycles::diagnostic::Restored, object.id, id, std::get<1>(key), 0, 0, uv, "Binding restored; authored material graph is active.");
		if (!flags) variant.diagnosticDetail.clear();
		variant.diagnosticActive = flags != 0; variant.diagnosticFlags = flags; variant.diagnosticUv = missingName;
		if (!variant.shader) variant.shader = scene.create_node<ccl::Shader>();
		variant.shader->set_graph(std::move(graph)); variant.shader->set_displacement_method(method); variant.shader->tag_update(&scene);
		variant.generation = generation; variant.metadataHash = metadataHash; variant.uvTransform = uvTransform; variant.uvLayout = object.uvLayout; variant.uv = uv; variant.flags = tagFlags;
		return variant.shader;
	}
	// G1: Object field 10 names the owner whose Mesh fields this object instances (own id = owner).
	static d::U64 InstanceSource(const d::Model& model, d::U64 id)
	{
		const auto *field = model.Get(d::Object, id, d::kInstanceField);
		return field ? d::R64(field->data()) : id;
	}
	// Drops a handle whose ownership mode changed; the next call recreates it from the model.
	void DropCopies(ccl::Scene& scene, ObjectHandle& h, std::size_t keep = 0)
	{
		if (h.copies.size() <= keep) return;
		// One pass over the scene: deleting thousands of nodes one by one is quadratic.
		ccl::set<ccl::Object *> removed(h.copies.begin() + std::ptrdiff_t(keep), h.copies.end());
		h.copies.resize(keep);
		scene.delete_nodes(removed);
	}
	// Placement array of one object. Every copy has the mesh and the properties of its object.
	void Copies(ccl::Scene& scene, const d::Model& model, const d::Model *previous, d::U64 id)
	{
		auto it = objects.find(id);
		if (it == objects.end() || !it->second.object || !it->second.mesh) return;
		auto& h = it->second;
		const auto *array = model.Get(d::Object, id, d::kArrayField);
		const std::size_t count = array ? d::R32(array->data() + 4) : 0, before = h.copies.size();
		DropCopies(scene, h, count);
		const bool rebound = !h.copies.empty() && h.copies.front()->get_geometry() != h.mesh;
		const bool moved = before == 0 || Changed(previous, model, d::Object, id, d::kArrayField);
		bool properties = false;
		for (unsigned field = 2; field <= cinecycles::extra::kObjectField; ++field)
			properties = properties || Changed(previous, model, d::Object, id, field);
		properties = properties || Changed(previous, model, d::Object, id, d::kLinkObjectField);
		if (!rebound && !moved && !properties && h.copies.size() == count) return;
		h.copies.reserve(count);
		for (std::size_t i = 0; i < count; ++i)
		{
			const bool created = i >= h.copies.size();
			if (created)
			{
				auto *object = scene.create_node<ccl::Object>();
				object->name = ccl::ustring("Cyclex:" + std::to_string(id) + ":" + std::to_string(i + 1));
				h.copies.push_back(object);
			}
			ccl::Object& object = *h.copies[i];
			bool changed = created;
			if (created || rebound) { object.set_geometry(h.mesh); changed = true; }
			if (created || moved)
			{
				const auto transform = Tfm(array->data() + 8 + i * 48);
				if (created || object.get_tfm() != transform) { object.set_tfm(transform); changed = true; }
			}
			if (created || properties)
			{
				object.set_visibility(h.object->get_visibility());
				object.set_use_holdout(h.object->get_use_holdout());
				object.set_pass_id(h.object->get_pass_id());
				object.set_lightgroup(h.object->get_lightgroup());
				object.set_receiver_light_set(h.object->get_receiver_light_set());
				object.set_blocker_shadow_set(h.object->get_blocker_shadow_set());
				object.set_shadow_terminator_geometry_offset(h.object->get_shadow_terminator_geometry_offset());
				object.set_shadow_terminator_shading_offset(h.object->get_shadow_terminator_shading_offset());
				changed = true;
			}
			if (changed) object.tag_update(&scene);
		}
	}
	void ResetHandle(ccl::Scene& scene, ObjectHandle& h)
	{
		DropCopies(scene, h);
		if (h.object) scene.delete_node(h.object);
		if (h.mesh && !h.shared) scene.delete_node(h.mesh);
		h = ObjectHandle{};
	}
	void Instance(ccl::Scene& scene, const d::Model& model, const d::Model *previous, d::U64 id, d::U64 source)
	{
		auto owner = objects.find(source);
		if (owner == objects.end() || !owner->second.mesh || owner->second.shared) return; // Model validation guarantees an owner.
		auto& h = objects[id];
		if (h.object && !h.shared) ResetHandle(scene, h);
		const bool created = !h.object;
		if (created)
		{
			h.id = id;
			h.object = scene.create_node<ccl::Object>();
			h.object->name = ccl::ustring("Cyclex:" + std::to_string(id));
		}
		const bool rebound = created || h.mesh != owner->second.mesh;
		if (rebound)
		{
			h.mesh = owner->second.mesh; h.shared = true; h.source = source;
			h.object->set_geometry(h.mesh);
			++instanceBinds;
		}
		ObjectState(scene, model, previous, id, h, rebound);
	}
	void Mesh(ccl::Scene& scene, const d::Model& model, const d::Model *previous, d::U64 id, bool clayChanged)
	{
		auto& h = objects[id];
		if (h.shared) ResetHandle(scene, h);
		// G3b: a subdivided mesh is rebuilt from the model whenever one of its inputs changes.
		const d::Bytes *subdivision = model.Get(d::Mesh, id, d::subdivision::kField);
		if (subdivision && !d::subdivision::Enabled(subdivision->data())) subdivision = nullptr; // Off tombstone
		if ((subdivision || h.subdivided) && h.mesh && SubdivisionInputsChanged(previous, model, id, clayChanged)) previous = nullptr;
		const auto *bytes = model.Get(d::Mesh, id, 1);
		const auto *p = bytes->data();
		const unsigned points = d::R32(p), faces = d::R32(p + 4), indices = 16 + points * 12,
									 shading = indices + faces * 12;
		const bool created = !h.mesh;
		if (created)
		{
			h.id = id;
			h.mesh = scene.create_node<ccl::Mesh>();
			h.object = scene.create_node<ccl::Object>();
			h.object->set_geometry(h.mesh);
			h.object->name = ccl::ustring("Cyclex:" + std::to_string(id));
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
		if (meshChanged || Changed(previous, model, d::Mesh, id, cinecycles::motion::kMeshField))
			ApplyDeformation(scene, *h.mesh, model, id, points);
		if (meshChanged)
			InvalidateTangents(h);
		const auto *uv = model.Get(d::Mesh, id, d::kUvField);
		const auto *oldUv = previous ? previous->Get(d::Mesh, id, d::kUvField) : nullptr;
		const bool uvChanged = uv != oldUv && (!uv || !oldUv || *uv != *oldUv);
		if (uvLayoutReset || uvChanged)
			UvAttributes(scene, h, uv);
		const auto *vertex = model.Get(d::Mesh, id, d::kAttributeField);
		const auto *oldVertex = previous ? previous->Get(d::Mesh, id, d::kAttributeField) : nullptr;
		if (uvLayoutReset || (vertex != oldVertex && (!vertex || !oldVertex || *vertex != *oldVertex)))
			VertexAttributes(scene, h, vertex);
		const auto *assignmentMap = model.Get(d::Mesh, id, d::binding::kMapField);
		const bool assignmentsChanged = clayChanged || created || Changed(previous, model, d::Mesh, id, d::binding::kMapField);
		if (assignmentsChanged)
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
			h.mesh->tag_update(&scene, false);
			++assignmentUpdates; // Shader slots/indices, not vertex/BVH topology uploads.
		}
		if (subdivision && (meshChanged || assignmentsChanged)) Subdivide(scene, h, model, id, subdivision->data());
		else if (!subdivision) h.subdivided = false; // the rebuilt triangle mesh (clear() reset the type)
		const bool metadataChanged = created || Changed(previous, model, d::Mesh, id, d::binding::kMetaField);
		if (metadataChanged)
		{
			auto found = model.fields.find({ id, d::Mesh, d::binding::kMetaField });
			h.bindingMetadata = found == model.fields.end() ? d::Value{} : found->second;
			++bindingMetadataUpdates; // M5/M6 consume per-assignment coordinate metadata.
		}
		const auto *clayValue = model.Get(d::Settings, 1, 1);
		const bool useClay = clayValue && d::R32(clayValue->data()) != 0;
		bool refresh = assignmentsChanged || metadataChanged || uvChanged || uvLayoutReset || h.shaderGenerations.size() != h.slots.size();
		for (unsigned slot = 0; !refresh && slot < h.slots.size(); ++slot)
			refresh = h.shaderGenerations[slot] != SlotGeneration(h, slot);
		if (refresh)
		{
			ccl::array<ccl::Node *> shaders;
			h.shaderGenerations.clear(); h.imageVariants.clear();
			bool bindingsChanged = h.mesh->get_used_shaders().size() != h.slots.size();
			for (unsigned slot = 0; slot < h.slots.size(); ++slot)
			{
				auto& material = materials.at(h.slots[slot]);
				auto *shader = useClay ? clay : BindingShader(scene, h.slots[slot], h, slot);
				h.shaderGenerations.push_back(SlotGeneration(h, slot));
				if (!useClay && (material.hasBindings || StackedSlot(h, slot))) h.imageVariants.push_back(&material.variants.at(ImageBinding(h, slot)));
				shaders.push_back_slow(shader);
				if (!bindingsChanged && h.mesh->get_used_shaders()[slot] != shader) bindingsChanged = true;
			}
			if (bindingsChanged)
			{
				// Cycles compiles a shader with reference_count()==0 as an empty
				// (black) program. A material created by an earlier/same delta is
				// unreferenced at that point; tag it used as Blender's geometry sync
				// does, so it is recompiled now that this mesh references it.
				for (ccl::Node *node : shaders) static_cast<ccl::Shader *>(node)->tag_used(&scene);
				h.mesh->set_used_shaders(shaders);
				// Slot indices can stay unchanged while the resolved Shader changes
				// (e.g. disconnecting the last texture switches variant -> base).
				// Cycles packs device tri_shader only when the shader socket is tagged.
				h.mesh->tag_shader_modified();
				h.mesh->tag_update(&scene, false);
			}
		}
		for (auto *variant : h.imageVariants) variant->live = true;
		ObjectState(scene, model, previous, id, h, created);
	}
	void ObjectState(ccl::Scene& scene, const d::Model& model, const d::Model *previous, d::U64 id, ObjectHandle& h, bool created)
	{
		bool objectChanged = created;
		if (created || Changed(previous, model, d::Object, id, 1))
		{
			h.object->set_tfm(Tfm(Data(model, d::Object, id, 1)));
			objectChanged = true;
			++transformUpdates;
		}
		if (created || Changed(previous, model, d::Object, id, cinecycles::motion::kObjectField))
		{
			{ auto motion = MotionTfm(model, d::Object, id, cinecycles::motion::kObjectField); h.object->set_motion(motion); }
			objectChanged = true;
		}
		bool propertiesChanged = created;
		for (unsigned field = 2; field <= cinecycles::extra::kObjectField; ++field)
			propertiesChanged = propertiesChanged || Changed(previous, model, d::Object, id, field);
		propertiesChanged = propertiesChanged || Changed(previous, model, d::Object, id, d::kLinkObjectField);
		if (propertiesChanged)
		{
			h.object->set_visibility(ObjectVisibility(model, id));
			h.object->set_use_holdout(ObjectWord(model, id, 4) != 0);
			h.object->set_pass_id(int(ObjectWord(model, id, 5)));
			h.object->set_lightgroup(ccl::ustring(cinecycles::worker::extra_passes::LightGroupName(ObjectWord(model, id, cinecycles::extra::kObjectField))));
			{
				// Light linking: receiver set (lights that skip this object) and blocker set; 0 = default.
				const auto *link = model.Get(d::Object, id, d::kLinkObjectField);
				h.object->set_receiver_light_set(link ? d::R32(link->data()) : 0u);
				h.object->set_blocker_shadow_set(link ? d::R32(link->data() + 4) : 0u);
			}
			h.object->set_shadow_terminator_geometry_offset(ObjectFloat(model, id, 6, 0.1f));
			h.object->set_shadow_terminator_shading_offset(ObjectFloat(model, id, 7));
			objectChanged = true;
			++objectPropertyUpdates;
		}
		if (objectChanged)
			h.object->tag_update(&scene);
	}
    #include "curve_scene.inc"
    #include "subdivision_scene.inc"
    #include "volume_scene.inc"
    void Particle(ccl::Scene& scene, const d::Model& model, const d::Model *previous, d::U64 id)
    {
        namespace f = d::particle;
        const unsigned count = d::R32(Data(model, d::Particle, id, f::Count));
        const bool created = !pointclouds.count(id);
        ccl::PointCloud *pc;
        ccl::Object *object;
        if (created)
        {
            pc = scene.create_node<ccl::PointCloud>();
            object = scene.create_node<ccl::Object>();
            object->name = ccl::ustring("CinecyclesParticle:" + std::to_string(id));
            object->set_geometry(pc);
            pointclouds[id] = pc;
            particleObjects[id] = object;
        }
        else { pc = pointclouds.at(id); object = particleObjects.at(id); }
        const bool topology = created || pc->num_points() != count;
        if (topology) pc->resize(int(count));
        bool geometryChanged = topology;
        if (topology || Changed(previous, model, d::Particle, id, f::Position))
        {
            auto *attribute = pc->attributes.find(ccl::ATTR_STD_POSITION);
            // Cycles point positions have a 12-byte packed stride, not float3's 16.
            auto *values = attribute->data_for_write<ccl::packed_float3>();
            const auto *p = Data(model, d::Particle, id, f::Position);
            for (unsigned i = 0; i < count; ++i) values[i] = Vec(p+i*12);
            attribute->modified = true;
            pc->tag_position_modified();
            geometryChanged = true;
        }
        if (topology || Changed(previous, model, d::Particle, id, f::Radius) ||
            Changed(previous, model, d::Particle, id, f::RadiusScale))
        {
            const float scale = d::RF(Data(model, d::Particle, id, f::RadiusScale));
            const auto *radii = Data(model, d::Particle, id, f::Radius);
            auto *attribute = pc->attributes.find(ccl::ATTR_STD_RADIUS);
            auto *values = attribute->data_for_write<float>();
            for (unsigned i = 0; i < count; ++i) values[i] = d::RF(radii+i*4)*scale;
            attribute->modified = true;
            pc->tag_radius_modified();
            geometryChanged = true;
        }
        if (topology || Changed(previous, model, d::Particle, id, f::Color))
        {
            // VertexColor is not a supported PointCloud standard attribute.
            // Reuse the named, typed per-point attribute path from Blender.
            auto *color = pc->attributes.add(ccl::ustring("cinecycles_particle_color"),
                ccl::TypeColor, ccl::ATTR_ELEMENT_VERTEX);
            auto *alpha = pc->attributes.add(ccl::ustring("cinecycles_particle_alpha"),
                ccl::TypeFloat, ccl::ATTR_ELEMENT_VERTEX);
            auto *rgb = color->data_for_write<ccl::packed_float3>();
            auto *a = alpha->data_for_write<float>();
            const auto *rgba = Data(model, d::Particle, id, f::Color);
            for (unsigned i = 0; i < count; ++i)
            {
                rgb[i] = Vec(rgba+i*16);
                a[i] = d::RF(rgba+i*16+12);
            }
            color->modified = alpha->modified = true;
            geometryChanged = true;
        }
        // Explicit author material wins. No hidden automatic Particle Material:
        // the NodeSpace preset is created/assigned explicitly by the user.
        const d::U64 material = d::R64(Data(model, d::Particle, id, f::Material));
        const auto *clayValue = model.Get(d::Settings, 1, 1);
        auto *shader = clayValue && d::R32(clayValue->data()) ? clay : materials.at(material).shader;
        if (created || pc->get_used_shaders().size() != 1 || pc->get_used_shaders()[0] != shader)
        {
            ccl::array<ccl::Node *> shaders;
            shaders.push_back_slow(shader);
            // Same rule as Blender sync: a shader compiled while unreferenced is
            // an empty (black) SVM program until tagged used.
            shader->tag_used(&scene);
            pc->set_used_shaders(shaders);
            for (unsigned i = 0; i < count; ++i) pc->get_shader()[i] = 0;
            pc->tag_shader_modified();
            geometryChanged = true;
        }
        else if (topology)
            for (unsigned i = 0; i < count; ++i) pc->get_shader()[i] = 0;
        if (geometryChanged) { pc->tag_update(&scene, topology); ++pointcloudUploads; }
        bool objectChanged = created;
        for (unsigned field : std::initializer_list<unsigned>{f::Transform, f::Visible, f::Rays, f::Holdout, f::PassId, f::Terminator, f::LightGroup, cinecycles::motion::kParticleField})
            objectChanged = objectChanged || Changed(previous, model, d::Particle, id, field);
        if (objectChanged)
        {
            object->set_tfm(Tfm(Data(model, d::Particle, id, f::Transform)));
            { auto motion = MotionTfm(model, d::Particle, id, cinecycles::motion::kParticleField); object->set_motion(motion); }
            object->set_visibility(d::R32(Data(model, d::Particle, id, f::Visible)) ?
                RayVisibility(d::R32(Data(model, d::Particle, id, f::Rays))) : 0);
            object->set_use_holdout(d::R32(Data(model, d::Particle, id, f::Holdout)) != 0);
            object->set_pass_id(int(d::R32(Data(model, d::Particle, id, f::PassId))));
            {const auto *group = model.Get(d::Particle, id, f::LightGroup);
             object->set_lightgroup(ccl::ustring(cinecycles::worker::extra_passes::LightGroupName(group ? d::R32(group->data()) : 0)));}
            const auto *terminator = Data(model, d::Particle, id, f::Terminator);
            object->set_shadow_terminator_geometry_offset(d::RF(terminator));
            object->set_shadow_terminator_shading_offset(d::RF(terminator+4));
            object->tag_update(&scene);
        }
    }
#include "worker/delta_lights.inc"

	void Sync(ccl::Scene& scene, const d::Model& model, const d::Model *previous)
	{
		// Camera navigation: nothing else differs from the synced base, so skip every per-entity walk.
		if (previous && model.cameraOnly && model.epoch == previous->epoch)
		{
			SyncCamera(scene, model, previous);
			return;
		}
		MakeCommon(scene);
        World(scene,model);
        RetireCurves(scene,model);
        RetireVolumes(scene,model);
		for (auto it = objects.begin(); it != objects.end();)
			if (!model.Present(d::Object, it->first))
			{
				DropCopies(scene, it->second);
				scene.delete_node(it->second.object);
				if (!it->second.shared) scene.delete_node(it->second.mesh);
				it = objects.erase(it);
			}
			else
				++it;
		for (auto it = lights.begin(); it != lights.end();)
			if (!model.Present(d::Light, it->first) || d::R32(Data(model,d::Light,it->first,4))==d::lighting::Dome)
			{
				scene.delete_node(it->second.object);
				scene.delete_node(it->second.light);
                if(it->second.shader)scene.delete_node(it->second.shader);
                DropGlow(scene,it->second);
				it = lights.erase(it);
			}
			else
				++it;
		for (auto it = pointclouds.begin(); it != pointclouds.end();)
		{
			if (!model.Present(d::Particle, it->first))
			{
				if (particleObjects.count(it->first)) { scene.delete_node(particleObjects[it->first]); particleObjects.erase(it->first); }
				scene.delete_node(it->second);
				it = pointclouds.erase(it);
			}
			else
				++it;
		}
		const d::U64 materialUpdatesBefore = materialUpdates, meshUploadsBefore = meshUploads;
		for (const auto& [key, value] : model.fields)
			if (key.field == 0 && d::R32(value->data()))
				if (key.kind == d::Material)
					Material(scene, model, previous, key.id);
		const bool clayChanged = Changed(previous, model, d::Settings, 1, 1);
		std::vector<d::U64> instances; // G1: bound after every owner mesh exists.
		for (const auto& [key, value] : model.fields)
			if (key.field == 0 && d::R32(value->data()))
			{
				if (key.kind == d::Object)
				{
					if (InstanceSource(model, key.id) != key.id) instances.push_back(key.id);
					else Mesh(scene, model, previous, key.id, clayChanged);
				}
				else 				if (key.kind == d::Light)
					Light(scene, model, previous, key.id);
				else if (key.kind == d::Particle)
					Particle(scene, model, previous, key.id);
                else if(key.kind==d::Curves)Curves(scene,model,previous,key.id);
                else if(key.kind==d::Volumes)Volumes(scene,model,previous,key.id);
			}
		for (d::U64 id : instances) Instance(scene, model, previous, id, InstanceSource(model, id));
		for (const auto& [key, value] : model.fields)
			if (key.kind == d::Object && key.field == d::kArrayField && model.Present(d::Object, key.id))
				Copies(scene, model, previous, key.id);
		// Assignments reuse stable Surface/Binding IDs across all parameter edits.
		// Every path shares the ready ImageManager.
		for (auto& [id, material] : materials)
			for (auto it = material.variants.begin(); it != material.variants.end();)
				if (!it->second.live) { scene.delete_node(it->second.shader); it = material.variants.erase(it); }
				else { it->second.live = false; ++it; }
		for (auto it = materials.begin(); it != materials.end();)
			if (!model.Present(d::Material, it->first))
			{
				scene.delete_node(it->second.shader);
				it = materials.erase(it);
			}
			else
				++it;
		// G3: Cycles applies true displacement in place (Mesh positions and corner
		// normals). After any material or mesh edit, re-upload affected meshes from the
		// accepted model so the next displacement starts from authored geometry and
		// never accumulates; a mesh that lost True/Both is restored once.
		if (materialUpdates != materialUpdatesBefore || meshUploads != meshUploadsBefore)
			for (auto& [id, h] : objects)
			{
				if (!h.mesh || h.shared || !model.Get(d::Mesh, id, 1)) continue;
				// G3b: Cycles re-dices only freshly synced subdivision data; rebuild on material edits.
				if (h.subdivided) { if (materialUpdates != materialUpdatesBefore) Mesh(scene, model, nullptr, id, true); continue; }
				const bool displacing = h.mesh->has_true_displacement();
				if (!displacing && !h.displaced) continue;
				Mesh(scene, model, nullptr, id, true);
				h.displaced = displacing;
			}
		SyncCamera(scene, model, previous);
	}
	void SyncCamera(ccl::Scene& scene, const d::Model& model, const d::Model *previous)
	{
		if (Changed(previous, model, d::Camera, 1, 1))
			scene.camera->set_matrix(Tfm(Data(model, d::Camera, 1, 1)));
		if (Changed(previous, model, d::Camera, 1, cinecycles::motion::kCameraField))
			{ auto motion = MotionTfm(model, d::Camera, 1, cinecycles::motion::kCameraField); scene.camera->set_motion(motion); }
		if (Changed(previous, model, d::Camera, 1, 2) || Changed(previous, model, d::Camera, 1, d::camera_lens::kFovMotionField))
			ApplyCameraFov(*scene.camera, model);
		if (Changed(previous, model, d::Camera, 1, 3) || Changed(previous, model, d::Camera, 1, d::camera_lens::kLensField))
			ApplyCameraLens(*scene.camera, model);
		if(Changed(previous,model,d::Camera,1,5))
  {
   if(const auto *field=model.Get(d::Camera,1,5))
   {
    const auto *p=field->data();scene.camera->set_focaldistance(d::RF(p));scene.camera->set_aperturesize(d::RF(p+4));
    scene.camera->set_blades(d::R32(p+8));scene.camera->set_bladesrotation(d::RF(p+12));scene.camera->set_aperture_ratio(d::RF(p+16));
   }
   else {scene.camera->set_aperturesize(0);scene.camera->set_blades(0);scene.camera->set_bladesrotation(0);scene.camera->set_aperture_ratio(1);}
  }
  // Native camera socket setters mark it modified; Session::reset below
		// schedules Camera::update. This pinned Cycles has no Camera::tag_update.
	}
	// Independent comparison reads actual native nodes, not the accepted byte cache.
	bool ValidateNative(ccl::Scene& scene, const d::Model& expected, std::string& error) const
	{
        if(!ValidateCurves(scene,expected,error))return false;
        if(!ValidateVolumes(scene,expected,error))return false;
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
		{
			const unsigned projection = d::R32(Data(expected, d::Camera, 1, 3));
			const ccl::CameraType type = projection == d::camera_lens::Perspective ? ccl::CAMERA_PERSPECTIVE :
				(projection == d::camera_lens::Orthographic ? ccl::CAMERA_ORTHOGRAPHIC : ccl::CAMERA_PANORAMA);
			if (scene.camera->get_camera_type() != type) return fail("camera projection", 1);
			if (const auto *lens = expected.Get(d::Camera, 1, d::camera_lens::kLensField))
				if (!closeEnough(scene.camera->get_nearclip(), d::RF(lens->data() + 28)) || !closeEnough(scene.camera->get_farclip(), d::RF(lens->data() + 32)) ||
						(type == ccl::CAMERA_PANORAMA && (!closeEnough(scene.camera->get_latitude_min(), d::RF(lens->data() + 12)) ||
						!closeEnough(scene.camera->get_longitude_max(), d::RF(lens->data() + 24)))))
					return fail("camera lens / clipping", 1);
		}
		if(const auto *v=expected.Get(d::Camera,1,4))
  {
   const float scale=CameraViewplaneScale(expected);
   const auto *p=v->data();
   if(!closeEnough(scene.camera->get_viewplane_left(),d::RF(p)*scale) || !closeEnough(scene.camera->get_viewplane_right(),d::RF(p+4)*scale) ||
    !closeEnough(scene.camera->get_viewplane_bottom(),d::RF(p+8)*scale) || !closeEnough(scene.camera->get_viewplane_top(),d::RF(p+12)*scale))return fail("camera viewplane / shift / sensor fit",1);
  }
  if(const auto *v=expected.Get(d::Camera,1,5))
  {
   const auto *p=v->data();
   if(!closeEnough(scene.camera->get_focaldistance(),d::RF(p)) || !closeEnough(scene.camera->get_aperturesize(),d::RF(p+4)) || scene.camera->get_blades()!=d::R32(p+8) ||
    !closeEnough(scene.camera->get_bladesrotation(),d::RF(p+12)) || !closeEnough(scene.camera->get_aperture_ratio(),d::RF(p+16)))return fail("camera DOF / bokeh",1);
  }
  std::set<d::U64> objectIds, materialIds, lightIds, particleIds;
		for (const auto& [key, value] : expected.fields)
			if (key.field == 0 && d::R32(value->data()))
			{
				if (key.kind == d::Object)
					objectIds.insert(key.id);
				else if (key.kind == d::Material)
					materialIds.insert(key.id);
				else if (key.kind == d::Light && !(d::R32(Data(expected,d::Light,key.id,4))==d::lighting::Dome && DarkDome(expected,key.id)))
					lightIds.insert(key.id);
				else if (key.kind == d::Particle)
					particleIds.insert(key.id);
			}
		if (objectIds.size() != objects.size() || lightIds.size() != lights.size()+domes.size() ||
				materialIds.size() != materials.size() ||
				particleIds.size() != pointclouds.size())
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
			if (const d::U64 source = InstanceSource(expected, id); source != id)
			{
				const auto owner = objects.find(source);
				if (!h.shared || owner == objects.end() || owner->second.shared || h.mesh != owner->second.mesh)
					return fail("instance geometry binding", id);
				continue; // Mesh, UV and bindings are validated on the owner.
			}
			// G3b: diced geometry differs from the triangle model by design; check the mode only.
			const auto *subdivisionField = expected.Get(d::Mesh, id, d::subdivision::kField);
			const bool subdivisionOn = subdivisionField && d::subdivision::Enabled(subdivisionField->data());
			if (h.subdivided || subdivisionOn)
			{
				if (!h.subdivided || !subdivisionOn || h.mesh->get_subdivision_type() == ccl::Mesh::SUBDIVISION_NONE)
					return fail("subdivision mode", id);
				continue;
			}
			const auto *p = Data(expected, d::Mesh, id, 1);
			const unsigned points = d::R32(p), faces = d::R32(p + 4), indices = 16 + points * 12,
										 shading = indices + faces * 12;
			if (h.mesh->num_verts() != points || h.mesh->num_triangles() != faces)
				return fail("mesh count", id);
			const auto *uv = expected.Get(d::Mesh, id, d::kUvField);
			if (h.uvAttributes.size() != (uv ? d::R32(uv->data() + 16) : 0u))
				return fail("UV map count", id);
			std::map<std::string, unsigned> expectedUvNames;
			d::U64 expectedLayout = 14695981039346656037ull;
			if (uv)
			{
				const auto *u = uv->data();
				unsigned cursor = d::kUvHeader;
				bool hasDefault = false;
				for (unsigned map = 0; map < d::R32(u + 16); ++map)
				{
					const unsigned ordinal = d::R32(u + cursor), nameBytes = d::R32(u + cursor + 4);
					const std::string authored(reinterpret_cast<const char *>(u + cursor + 8), nameBytes);
					if (!authored.empty() && !expectedUvNames.emplace(authored, ordinal).second) expectedUvNames[authored] = d::binding::kNoUv;
					expectedLayout = d::Hash(u + cursor, 8 + nameBytes, expectedLayout);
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
			if (h.uvNames != expectedUvNames || h.uvLayout != expectedLayout || h.id != id) return fail("UV name registry/layout", id);
			// G3: true displacement legitimately moves native positions/corner normals.
			const bool displacedNative = h.displaced || h.mesh->has_true_displacement();
			for (unsigned i = 0; i < points; ++i)
				if (!displacedNative && !vectorNear(h.mesh->get_position()[i], p + 16 + i * 12))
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
				ccl::Shader *wanted = useClay ? clay : material->second.shader;
				if (!useClay && (d::material::NeedsBinding(material->second.structure.data()) || StackedSlot(h, unsigned(slot))))
				{
					const auto variant = material->second.variants.find(ImageBinding(h, unsigned(slot)));
					if (variant == material->second.variants.end() || variant->second.generation != SlotGeneration(h, unsigned(slot)))
						return fail("image UV binding generation", id);
					const auto [uvOrdinal, uvFlags] = BindingUv(h, unsigned(slot));
					const auto transform = UvTransform(h, unsigned(slot));
					if (variant->second.metadataHash != SlotMetadataHash(h,unsigned(slot)) || variant->second.uvTransform != transform || variant->second.uvLayout != h.uvLayout || variant->second.uv != uvOrdinal || variant->second.flags != uvFlags) return fail("image UV transform/layout", id);
					wanted = variant->second.shader;
				}
				if (h.mesh->get_used_shaders()[slot] != wanted)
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
						if (!displacedNative && !vectorNear(attr->data<ccl::packed_normal>()[i * 3 + j].decode(), s + 12 + j * 12, 0.0002f))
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
					h.nodes.size() != d::R32(p + 4) || h.editable->nodes.size() != h.nodes.size() + 1 + MaterialConvertCount(structure, h.nodes) ||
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
					const auto actual = GetMaterialValue(foundNode->second, type, socket);
					if (actual.size() + d::material::kValueHeader != value.size()) return fail("native material value size", id);
					if (d::material::ParameterType(type, socket) == d::material::Utf8 || d::material::ParameterType(type, socket) == d::material::Word)
					{
						if (std::memcmp(actual.data(), value.data() + d::material::kValueHeader, actual.size())) return fail("native image parameter", id);
					}
					else
					for (unsigned offset = 0; offset < value.size() - d::material::kValueHeader; offset += 4)
						if (!closeEnough(d::RF(actual.data() + offset), d::RF(value.data() + d::material::kValueHeader + offset)))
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
							wanted = h.nodes.at(d::R32(link))->output(d::material::OutputName(d::material::TypeOf(p, d::R32(link)), d::R32(link + 4)));
					}
					if (!MaterialConnection(input, wanted)) return fail("native material connection", id);
				}
			}
			const unsigned surface = d::R32(p + 12), displacement = d::material::DisplacementRoot(p);
			ccl::ShaderOutput *wantedDisplacement = displacement ? h.nodes.at(displacement)->output(d::material::OutputName(d::material::DisplacementOutput)) : nullptr;
			const unsigned volumeRoot = d::material::VolumeRoot(p);
			ccl::ShaderOutput *wantedVolume = volumeRoot ? h.nodes.at(volumeRoot)->output("Closure") : nullptr;
			if (h.editable->output()->input("Surface")->link != h.nodes.at(surface)->output(d::material::OutputName(d::material::TypeOf(p, surface))) ||
					h.editable->output()->input("Volume")->link != wantedVolume || h.editable->output()->input("Displacement")->link != wantedDisplacement ||
					h.submittedHash != hash)
				return fail("submitted material/surface", id);
		}
		for (d::U64 id : lightIds)
		{
            const unsigned wantedType=d::R32(Data(expected,d::Light,id,4));
            if(wantedType==d::lighting::Dome)
            {
                const auto found=domes.find(id);
                if(found==domes.end() || !worldLight || !worldObject || !worldShader || !worldEditable ||
                   scene.background->get_shader()!=worldShader || worldObject->get_geometry()!=worldLight ||
                   !vectorNear(found->second.tint->get_vector2(),Data(expected,d::Light,id,2)))return fail("Dome background/shader",id);
                const auto *skyField=expected.Get(d::Light,id,d::lighting::kSky);
                const bool sky=skyField && (d::R32(skyField->data()+8)&d::lighting::Enabled);
                if(sky!=bool(found->second.sky))return fail("Dome sky",id);
                if(sky)
                {
                    if(!closeEnough(found->second.sky->get_turbidity(),d::RF(skyField->data()+12)) ||
                       !closeEnough(found->second.sky->get_sun_size(),d::RF(skyField->data()+24)))return fail("Dome sky parameters",id);
                    if(!found->second.background || bool(found->second.cameraMask)==bool(d::R32(Data(expected,d::Light,id,11))))return fail("Dome camera visibility",id);
                    continue;
                }
                const auto path=LightPath(expected,id,d::lighting::kImage);
                if(!path.empty() && ccl::path_is_file(path) && !found->second.image)return fail("Dome texture missing",id);
                if(found->second.image && (found->second.image->get_filename().string()!=path || found->second.image->get_colorspace()!=LightColorspace(expected,id) ||
                    found->second.image->get_projection()!=(LightWord(expected,id,12,0)?ccl::NODE_ENVIRONMENT_MIRROR_BALL:ccl::NODE_ENVIRONMENT_EQUIRECTANGULAR)))return fail("Dome image",id);
                if(found->second.image)
                {
                    const auto u=Vec(Data(expected,d::Light,id,5)),v=Vec(Data(expected,d::Light,id,6)),n=Vec(Data(expected,d::Light,id,7));
                    const ccl::float3 basis[3]={(LightWord(expected,id,4,0)&d::lighting::Flip)?-u:u,-n,v};
                    for(unsigned axis=0;axis<3;++axis)
                    {
                        const auto *node=found->second.basis[axis];if(!node)return fail("Dome rotation node",id);
                        const auto actual=node->get_vector2(),wanted=basis[axis];
                        if(!closeEnough(actual.x,wanted.x)||!closeEnough(actual.y,wanted.y)||!closeEnough(actual.z,wanted.z))return fail("Dome rotation/flip",id);
                    }
                }
                if(!found->second.background || bool(found->second.cameraMask)==bool(d::R32(Data(expected,d::Light,id,11))))return fail("Dome camera visibility",id);
                continue;
            }
			auto found = lights.find(id);
			if (found == lights.end())
				return fail("light missing", id);
			const auto& h = found->second;
			const unsigned type = d::R32(Data(expected, d::Light, id, 4));
			const auto position = Vec(Data(expected, d::Light, id, 1));
			ccl::Transform wanted = ccl::transform_translate(position);
			if (type || !LightPath(expected,id,d::lighting::kImage).empty() || !LightPath(expected,id,d::lighting::kIes).empty())
			{
				const auto u = Vec(Data(expected, d::Light, id, 5)), v = Vec(Data(expected, d::Light, id, 6)),
									 n = Vec(Data(expected, d::Light, id, 7));
				wanted = ccl::make_transform(
					u.x, v.x, -n.x, position.x, u.y, v.y, -n.y, position.y, u.z, v.z, -n.z, position.z);
			}
			const unsigned visible = d::R32(Data(expected, d::Light, id, 11))
																 ? ccl::PATH_RAY_VISIBILITY_OBJECT_ALL
																 : ccl::PATH_RAY_VISIBILITY_OBJECT_ALL & ~ccl::PATH_RAY_VISIBILITY_CAMERA;
			if (h.object->get_tfm() != wanted || h.object->get_visibility() != visible ||
					h.object->get_geometry() != h.light)
				return fail("light transform/visibility", id);
			const bool inactivePortal = PortalFlag(expected, id) && !PortalActive(expected, id);
			if (h.type != type || (inactivePortal ? h.light->get_strength() != ccl::zero_float3()
			                                      : !vectorNear(h.light->get_strength(), Data(expected, d::Light, id, 2))))
				return fail("light type/strength", id);
			if ((type==0 || type==d::lighting::Spot) && !closeEnough(static_cast<ccl::PointLight *>(h.light)->get_radius(),
																d::RF(Data(expected, d::Light, id, 3))))
				return fail("light radius", id);
            const unsigned flags=LightWord(expected,id,4,d::lighting::CastShadow|d::lighting::Mis|d::lighting::Normalize);
            if(h.light->get_cast_shadow()!=bool(flags&d::lighting::CastShadow) || h.light->get_use_mis()!=bool(flags&d::lighting::Mis) ||
               h.light->get_use_caustics()!=bool(flags&d::lighting::Caustics) || h.light->get_normalize()!=bool(flags&d::lighting::Normalize) || h.light->get_max_bounces()!=int(LightWord(expected,id,8,1024)))return fail("light sampling properties",id);
            if(type==d::lighting::Spot && (!closeEnough(static_cast<ccl::SpotLight*>(h.light)->get_angle(),LightFloat(expected,id,20,.785398163f)) ||
                !closeEnough(static_cast<ccl::SpotLight*>(h.light)->get_smooth(),LightFloat(expected,id,24,0))))return fail("spot parameters",id);
            if(type==d::lighting::Sun && !closeEnough(static_cast<ccl::SunLight*>(h.light)->get_angle(),LightFloat(expected,id,28,.00918043f)))return fail("sun angle",id);
            if(!h.shader || !h.editable || h.light->get_used_shaders().size()!=1 || h.light->get_used_shaders()[0]!=h.shader)return fail("light shader binding",id);
            if(!LightPath(expected,id,d::lighting::kImage).empty() && ccl::path_is_file(LightPath(expected,id,d::lighting::kImage)) && !h.image)return fail("light image missing",id);
            if(h.image && (h.image->get_filename().string()!=LightPath(expected,id,d::lighting::kImage) || h.image->get_colorspace()!=LightColorspace(expected,id)))return fail("light texture",id);
            if(h.ies && (h.ies->get_filename().string()!=LightPath(expected,id,d::lighting::kIes) || !closeEnough(h.ies->get_strength(),LightFloat(expected,id,32,1))))return fail("IES parameters",id);
			if (type==1 || type==2)
			{
				const auto *area = static_cast<ccl::AreaLight *>(h.light);
				if (!closeEnough(area->get_sizeu(), d::RF(Data(expected, d::Light, id, 8))) ||
						!closeEnough(area->get_sizev(), d::RF(Data(expected, d::Light, id, 9))) ||
						!closeEnough(area->get_spread(), d::RF(Data(expected, d::Light, id, 10))) ||
						area->get_ellipse() != (type == 2) || area->get_is_portal()!=PortalActive(expected,id))
					return fail("area parameters", id);
			}
		}
        for (d::U64 id : particleIds)
        {
            namespace f = d::particle;
            const auto cloud = pointclouds.find(id);
            const auto instance = particleObjects.find(id);
            if (cloud == pointclouds.end() || instance == particleObjects.end()) return fail("particle missing", id);
            const auto *pc = cloud->second;
            const auto *object = instance->second;
            const unsigned count = d::R32(Data(expected,d::Particle,id,f::Count));
            if (pc->num_points() != count || object->get_geometry() != pc ||
                std::find(scene.objects.begin(),scene.objects.end(),object) == scene.objects.end())
                return fail("particle geometry/count", id);
            const auto *position = pc->attributes.find(ccl::ATTR_STD_POSITION);
            const auto *radius = pc->attributes.find(ccl::ATTR_STD_RADIUS);
            const auto *color = pc->attributes.find(ccl::ustring("cinecycles_particle_color"));
            const auto *alpha = pc->attributes.find(ccl::ustring("cinecycles_particle_alpha"));
            if (!position || !radius || !color || !alpha) return fail("particle attributes",id);
            const auto *pos = position->data<ccl::packed_float3>();
            const auto *rad = radius->data<float>();
            const auto *rgb = color->data<ccl::packed_float3>();
            const auto *a = alpha->data<float>();
            const auto *p = Data(expected,d::Particle,id,f::Position);
            const auto *r = Data(expected,d::Particle,id,f::Radius);
            const auto *c = Data(expected,d::Particle,id,f::Color);
            const float scale = d::RF(Data(expected,d::Particle,id,f::RadiusScale));
            for (unsigned i = 0; i < count; ++i)
                if (!closeEnough(pos[i].x,d::RF(p+i*12)) || !closeEnough(pos[i].y,d::RF(p+i*12+4)) ||
                    !closeEnough(pos[i].z,d::RF(p+i*12+8)) || !closeEnough(rad[i],d::RF(r+i*4)*scale) ||
                    !closeEnough(rgb[i].x,d::RF(c+i*16)) || !closeEnough(rgb[i].y,d::RF(c+i*16+4)) ||
                    !closeEnough(rgb[i].z,d::RF(c+i*16+8)) || !closeEnough(a[i],d::RF(c+i*16+12)) ||
                    pc->get_shader()[i] != 0) return fail("particle array/shader index",id);
            const auto *clayValue = expected.Get(d::Settings,1,1);
            const auto material = d::R64(Data(expected,d::Particle,id,f::Material));
            const auto *shader = clayValue && d::R32(clayValue->data()) ? clay : materials.at(material).shader;
            if (pc->get_used_shaders().size() != 1 || pc->get_used_shaders()[0] != shader)
                return fail("particle material",id);
            const auto *terminator = Data(expected,d::Particle,id,f::Terminator);
            if (object->get_tfm() != Tfm(Data(expected,d::Particle,id,f::Transform)) ||
                object->get_visibility() != (d::R32(Data(expected,d::Particle,id,f::Visible)) ?
                    RayVisibility(d::R32(Data(expected,d::Particle,id,f::Rays))) : 0) ||
                object->get_use_holdout() != bool(d::R32(Data(expected,d::Particle,id,f::Holdout))) ||
                object->get_pass_id() != int(d::R32(Data(expected,d::Particle,id,f::PassId))) ||
                !closeEnough(object->get_shadow_terminator_geometry_offset(),d::RF(terminator)) ||
                !closeEnough(object->get_shadow_terminator_shading_offset(),d::RF(terminator+4)))
                return fail("particle transform/visibility/properties",id);
        }
		return true;
	}
};
}
