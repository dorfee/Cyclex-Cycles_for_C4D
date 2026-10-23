// SPDX-License-Identifier: GPL-3.0-or-later
/* Corner-normal adapter derived from Blender intern/cycles/blender/mesh.cpp.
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
inline ccl::Transform Matrix(const std::array<float,12>& m) {
  return ccl::make_transform(m[0],m[1],m[2],m[3],m[4],m[5],m[6],m[7],m[8],m[9],m[10],m[11]);
}
inline ccl::float3 Vector(const std::array<float,3>& v) { return ccl::make_float3(v[0],v[1],v[2]); }
inline void BuildScene(ccl::Scene& scene,const cinecycles::scene::Snapshot& s) {
  scene.camera->set_matrix(Matrix(s.camera));
  scene.camera->set_camera_type(s.camera_projection ? ccl::CAMERA_PANORAMA : ccl::CAMERA_PERSPECTIVE);
  if(s.camera_projection) scene.camera->set_panorama_type(ccl::PANORAMA_EQUIRECTANGULAR);
  scene.camera->set_fov(s.fov);
  // Existing Cycles shader nodes; no BSDF implementation is copied or recreated.
  ccl::array<ccl::Node*> shaders;
  const std::vector<cinecycles::scene::Material> legacy{{s.color,{0,0,0}}};
  const auto& materials=s.materials.empty()?legacy:s.materials;
  for(const auto& source:materials) {
    auto graph=ccl::make_unique<ccl::ShaderGraph>();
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
    auto* material=scene.create_node<ccl::Shader>();
    material->set_graph(std::move(graph)); material->tag_update(&scene);
    shaders.push_back_slow(material);
  }
  auto* mesh=scene.create_node<ccl::Mesh>();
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
  mesh->set_used_shaders(shaders);
  auto* object=scene.create_node<ccl::Object>();
  object->set_geometry(mesh); object->set_tfm(Matrix(s.transform));
  object->name=ccl::ustring(std::to_string(s.object_id));
  for(const auto& source:s.lights) {
  auto* light=scene.create_node<ccl::PointLight>();
  auto emission_graph=ccl::make_unique<ccl::ShaderGraph>();
  auto* emission=emission_graph->create_node<ccl::EmissionNode>();
  emission->set_color(ccl::make_float3(1,1,1)); emission->set_strength(1);
  emission_graph->connect(emission->output("Emission"),emission_graph->output()->input("Surface"));
  auto* light_shader=scene.create_node<ccl::Shader>();
  light_shader->set_graph(std::move(emission_graph)); light_shader->tag_update(&scene);
  ccl::array<ccl::Node*> light_shaders; light_shaders.push_back_slow(light_shader);
  light->set_used_shaders(light_shaders);
  light->set_strength(Vector(source.strength));
  light->set_radius(source.radius);
  auto* lamp=scene.create_node<ccl::Object>();
  lamp->set_geometry(light);
  lamp->set_tfm(ccl::transform_translate(Vector(source.position)));
  lamp->set_visibility(ccl::PATH_RAY_VISIBILITY_ALL & ~ccl::PATH_RAY_VISIBILITY_CAMERA);
  }
}
}
