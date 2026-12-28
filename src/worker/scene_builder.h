// SPDX-License-Identifier: GPL-3.0-or-later
/* Corner-normal and area-light adapters derived from Blender
 * intern/cycles/blender/mesh.cpp and light.cpp.
 * SPDX-FileCopyrightText: 2011-2022 Blender Foundation
 * SPDX-License-Identifier: Apache-2.0
 * Shader graph and scene glue: Cinecycles, GPL-3.0-or-later.
 * See licenses/PROVENANCE.md; upstream files are unchanged.
 */
#pragma once
#include "shared/scene_snapshot.h"
#include "scene/camera.h"
#include "scene/attribute.h"
#include "scene/light.h"
#include "scene/mesh.h"
#include "scene/object.h"
#include "scene/scene.h"
#include "scene/shader.h"
#include "scene/shader_graph.h"
#include "scene/shader_nodes.h"
#include "util/transform.h"

namespace cinecycles::worker {
// Own bridge handles, never sent across IPC. Cycles owns the pointed-to nodes.
struct SceneState {
  ccl::Mesh* mesh=nullptr;
  ccl::Object* object=nullptr;
  std::vector<ccl::Shader*> materials;
  std::vector<ccl::Light*> lights;
  std::vector<ccl::Object*> lamps;
};
inline bool SameLayout(const scene::Snapshot& a, const scene::Snapshot& b) {
  if (a.materials.size()!=b.materials.size() || a.lights.size()!=b.lights.size()) return false;
  for (size_t i=0;i<a.lights.size();++i) if (a.lights[i].type!=b.lights[i].type) return false;
  return true;
}
inline ccl::Transform Matrix(const std::array<float,12>& m) {
  return ccl::make_transform(m[0],m[1],m[2],m[3],m[4],m[5],m[6],m[7],m[8],m[9],m[10],m[11]);
}
inline ccl::float3 Vector(const std::array<float,3>& v) { return ccl::make_float3(v[0],v[1],v[2]); }
struct SceneSyncStats {
  bool geometry_changed=false;
};
inline void SyncScene(ccl::Scene& scene,const cinecycles::scene::Snapshot& s,
                      const cinecycles::scene::Snapshot* previous, SceneState& state,
                      SceneSyncStats* stats=nullptr) {
  scene.camera->set_matrix(Matrix(s.camera));
  scene.camera->set_camera_type(s.camera_projection ? ccl::CAMERA_PANORAMA : ccl::CAMERA_PERSPECTIVE);
  if(s.camera_projection) scene.camera->set_panorama_type(ccl::PANORAMA_EQUIRECTANGULAR);
  scene.camera->set_fov(s.fov);
  // Existing Cycles shader nodes; no BSDF implementation is copied or recreated.
  ccl::array<ccl::Node*> shaders;
  const std::vector<cinecycles::scene::Material> legacy{{s.color,{0,0,0}}};
  const auto& materials=s.materials.empty()?legacy:s.materials;
  size_t material_index=0;
  for(const auto& source:materials) {
    const size_t index=material_index++;
    const bool unchanged=previous && (s.materials.empty() ? s.color==previous->color :
      source==previous->materials[index]);
    if (unchanged) { shaders.push_back_slow(state.materials[index]); continue; }
    auto graph=ccl::make_unique<ccl::ShaderGraph>();
    if(source.model==1) {
      auto* bsdf=graph->create_node<ccl::PrincipledBsdfNode>();
      bsdf->set_base_color(Vector(source.color));
      bsdf->set_roughness(source.roughness); bsdf->set_metallic(source.metallic);
      bsdf->set_ior(source.ior); bsdf->set_specular_ior_level(source.specular);
      bsdf->set_transmission_weight(source.transmission); bsdf->set_alpha(source.alpha);
      bsdf->set_emission_color(Vector(source.emission)); bsdf->set_emission_strength(1);
      graph->connect(bsdf->output("BSDF"),graph->output()->input("Surface"));
    }
    else {
    auto* diffuse=graph->create_node<ccl::DiffuseBsdfNode>();
    diffuse->set_color(Vector(source.color));
    if(source.emission[0]>0 || source.emission[1]>0 || source.emission[2]>0) {
      auto* emission=graph->create_node<ccl::EmissionNode>();
      emission->set_color(Vector(source.emission)); emission->set_strength(1);
      auto* add=graph->create_node<ccl::AddClosureNode>();
      graph->connect(diffuse->output("BSDF"),add->input("Closure1"));
      graph->connect(emission->output("Emission"),add->input("Closure2"));
      graph->connect(add->output("Closure"),graph->output()->input("Surface"));
    }
    else graph->connect(diffuse->output("BSDF"),graph->output()->input("Surface"));
    }
    auto* material=previous ? state.materials[index] : scene.create_node<ccl::Shader>();
    if (!previous) state.materials.push_back(material);
    material->set_graph(std::move(graph)); material->tag_update(&scene);
    shaders.push_back_slow(material);
  }
  auto* mesh=previous ? state.mesh : scene.create_node<ccl::Mesh>();
  state.mesh=mesh;
  const bool geometry_changed=!previous || s.vertices!=previous->vertices ||
    s.triangles!=previous->triangles || s.shading!=previous->shading;
  if (stats) stats->geometry_changed=geometry_changed;
  if (geometry_changed) {
  if (previous) mesh->clear(true);
  mesh->resize_mesh(static_cast<int>(s.vertices.size()),static_cast<int>(s.triangles.size()));
  auto* positions=mesh->get_position_for_write();
  for (size_t i=0;i<s.vertices.size();++i) positions[i]=Vector(s.vertices[i]);
  auto* indices=mesh->get_triangles().data();
  for (size_t i=0;i<s.triangles.size();++i) {
    for (size_t j=0;j<3;++j) indices[i*3+j]=static_cast<int>(s.triangles[i][j]);
    mesh->get_shader()[i]=s.shading.empty()?0:static_cast<int>(s.shading[i].material);
    mesh->get_smooth()[i]=!s.shading.empty() && s.shading[i].smooth;
  }
  bool has_smooth=false;
  for(const auto& face:s.shading) has_smooth=has_smooth || face.smooth;
  if(has_smooth) {
    // Blender mesh adapter pattern: preserve distinct normals at each triangle corner.
    auto* attribute=mesh->attributes.add(ccl::ATTR_STD_CORNER_NORMAL);
    auto* normals=attribute->data_for_write<ccl::packed_normal>();
    for(size_t i=0;i<s.shading.size();++i) {
      // Cycles mesh.cpp::pack_shaders makes every triangle smooth when corner
      // normals exist. Encode flatness with its geometric normal, never a zero
      // packed_normal (octahedral zero decodes near +Z).
      const auto& triangle=s.triangles[i];
      const auto flat=ccl::safe_normalize(ccl::cross(
        positions[triangle[1]]-positions[triangle[0]],
        positions[triangle[2]]-positions[triangle[0]]));
      for(size_t j=0;j<3;++j)
        normals[i*3+j]=ccl::packed_normal(s.shading[i].smooth ? Vector(s.shading[i].normals[j]) : flat);
    }
  }
  mesh->tag_position_modified();
  mesh->tag_update(&scene,!previous || s.triangles!=previous->triangles || s.vertices.size()!=previous->vertices.size());
  }
  mesh->set_used_shaders(shaders);
  auto* object=previous ? state.object : scene.create_node<ccl::Object>();
  state.object=object;
  object->set_geometry(mesh); object->set_tfm(Matrix(s.transform));
  object->name=ccl::ustring(std::to_string(s.object_id));
  if (geometry_changed || !previous || s.transform!=previous->transform) object->tag_update(&scene);
  size_t light_index=0;
  for(const auto& source:s.lights) {
  const size_t index=light_index++;
  if (previous && source==previous->lights[index]) continue;
  // Blender sync_light's native AreaLight configuration; no emitter mesh approximation.
  ccl::Light* light=nullptr;
  if(source.type!=0) {
    auto* area=previous ? static_cast<ccl::AreaLight*>(state.lights[index]) : scene.create_node<ccl::AreaLight>();
    area->set_sizeu(source.size_u);area->set_sizev(source.size_v);
    area->set_ellipse(source.type==2);area->set_spread(source.spread);
    light=area;
  } else {
    auto* point=previous ? static_cast<ccl::PointLight*>(state.lights[index]) : scene.create_node<ccl::PointLight>();point->set_radius(source.radius);light=point;
  }
  if (!previous) {
  state.lights.push_back(light);
  auto emission_graph=ccl::make_unique<ccl::ShaderGraph>();
  auto* emission=emission_graph->create_node<ccl::EmissionNode>();
  emission->set_color(ccl::make_float3(1,1,1)); emission->set_strength(1);
  emission_graph->connect(emission->output("Emission"),emission_graph->output()->input("Surface"));
  auto* light_shader=scene.create_node<ccl::Shader>();
  light_shader->set_graph(std::move(emission_graph)); light_shader->tag_update(&scene);
  ccl::array<ccl::Node*> light_shaders; light_shaders.push_back_slow(light_shader);
  light->set_used_shaders(light_shaders);
  }
  light->set_strength(Vector(source.strength));
  auto* lamp=previous ? state.lamps[index] : scene.create_node<ccl::Object>();
  if (!previous) state.lamps.push_back(lamp);
  lamp->set_geometry(light);
  if(source.type!=0) {
    // Native C4D light points along +Z; Cycles AreaLight emits along local -Z.
    const auto& u=source.u;const auto& v=source.v;const auto& n=source.normal;const auto& p=source.position;
    lamp->set_tfm(ccl::make_transform(u[0],v[0],-n[0],p[0],u[1],v[1],-n[1],p[1],u[2],v[2],-n[2],p[2]));
  } else lamp->set_tfm(ccl::transform_translate(Vector(source.position)));
  lamp->set_visibility(source.visible ? ccl::PATH_RAY_VISIBILITY_OBJECT_ALL :
    ccl::PATH_RAY_VISIBILITY_OBJECT_ALL & ~ccl::PATH_RAY_VISIBILITY_CAMERA);
  light->tag_update(&scene); lamp->tag_update(&scene);
  }
}
inline void BuildScene(ccl::Scene& scene,const cinecycles::scene::Snapshot& s) {
  SceneState state;
  SyncScene(scene,s,nullptr,state);
}
}
