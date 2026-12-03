// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shared/protocol_v1.h"
#include "shared/scene_limits.h"
#include <array>
#include <bit>
#include <cmath>
#include <vector>
#include <utility>

namespace cinecycles::scene {
inline constexpr std::uint32_t kFeatureSnapshot = 1u << 2;
inline constexpr std::uint32_t kFeatureMultiLight = 1u << 4;
inline constexpr std::uint32_t kFeatureRenderTags = 1u << 5;
inline constexpr std::uint32_t kFeatureShading = 1u << 6;
inline constexpr std::uint32_t kFeaturePrincipled = 1u << 7;
inline constexpr std::uint32_t kFeatureAreaLight = 1u << 9;
struct Material {
	bool operator==(const Material&) const = default;
  std::array<float,3> color{}, emission{};
  std::uint32_t model=0; // 0: legacy diffuse/emission, 1: Cycles Principled.
  float roughness=.5f, metallic=0, ior=1.5f, specular=.5f, transmission=0, alpha=1;
};
struct TriangleShading {
	bool operator==(const TriangleShading&) const = default;
  std::uint32_t material=0;
  bool smooth=false;
  std::array<std::array<float,3>,3> normals{};
};
struct PointLight {
	bool operator==(const PointLight&) const = default;
  std::array<float,3> position{}, strength{}; float radius=0.1f;
  std::uint32_t type=0; // 0 omni, 1 rectangle, 2 disc/ellipse.
  std::array<float,3> u{1,0,0}, v{0,1,0}, normal{0,0,1};
  float size_u=1, size_v=1, spread=3.14159265f;
  bool visible=false;
};
// Minimal explicit schema: one perspective camera, mesh, diffuse material, point light.
// Matrices: 3x4 affine, row-major; right-handed coordinates, camera looks along +Z.
struct Snapshot {
  std::uint64_t object_id = 0;
  std::array<float,12> camera{}, transform{};
  float fov = 0;
  std::uint32_t camera_projection = 0;
  std::array<float,3> color{}, light_position{}, light_strength{};
  std::vector<PointLight> lights;
  std::vector<Material> materials;
  std::vector<TriangleShading> shading;
  std::vector<std::array<float,3>> vertices;
  std::vector<std::array<std::uint32_t,3>> triangles;
};
inline float Float(std::span<const std::byte> data, size_t offset) {
  return std::bit_cast<float>(protocol::ReadU32LE(data,offset));
}
inline bool Invertible(const std::array<float,12>& m) {
  const double det = static_cast<double>(m[0])*(static_cast<double>(m[5])*m[10]-static_cast<double>(m[6])*m[9])
    - static_cast<double>(m[1])*(static_cast<double>(m[4])*m[10]-static_cast<double>(m[6])*m[8])
    + static_cast<double>(m[2])*(static_cast<double>(m[4])*m[9]-static_cast<double>(m[5])*m[8]);
  return std::isfinite(det) && std::abs(det) > 1e-12;
}
inline bool Decode(std::span<const std::byte> data, Snapshot& output) {
  using namespace protocol;
  if (data.size() < 156 || data.size() > scene_limits::kMaxSnapshotBytes) return false;
  const auto schema=ReadU32LE(data,0);
  if(schema!=1 && schema!=2 && schema!=3 && schema!=4 && schema!=5 && schema!=6) return false;
  const auto vertices = ReadU32LE(data,148), triangles = ReadU32LE(data,152);
  const std::uint64_t geometry_end=156ull+static_cast<std::uint64_t>(vertices)*12+static_cast<std::uint64_t>(triangles)*12;
  if(vertices<3 || !triangles || geometry_end>data.size()) return false;
  std::uint32_t extra=0, rich_lights=0;
  if(schema==1) { if(geometry_end!=data.size()) return false; }
  else if(schema==2) {
    if(geometry_end+4>data.size()) return false;
    extra=ReadU32LE(data,static_cast<size_t>(geometry_end));
    if(!extra || extra>4095 || geometry_end+4+static_cast<std::uint64_t>(extra)*24!=data.size()) return false;
    for(size_t offset=static_cast<size_t>(geometry_end)+4;offset<data.size();offset+=4) {
      const float v=Float(data,offset);
      if(!std::isfinite(v) || std::abs(v)>1e9f || ((offset-geometry_end-4)%24>=12 && v<0)) return false;
    }
  }
  std::uint64_t rich_end=0;
  std::uint32_t material_count=0;
  const size_t material_stride=schema>=5?52:24, color_offset=schema>=5?4:0;
  const size_t light_stride=schema==6?84:28;
  if(schema>=3) {
    if(geometry_end+8>data.size()) return false;
    rich_lights=ReadU32LE(data,static_cast<size_t>(geometry_end));
    rich_end=geometry_end+8+static_cast<std::uint64_t>(rich_lights)*light_stride;
    if(!rich_lights || rich_lights>4096 || rich_end>data.size() || (schema==3 && rich_end!=data.size())) return false;
    for(size_t i=0;i<rich_lights;++i) for(size_t j=0;j<7;++j) {
      const float v=Float(data,static_cast<size_t>(geometry_end)+4+i*light_stride+j*4);
      if(!std::isfinite(v) || std::abs(v)>1e9f || (j>=3 && v<0)) return false;
    }
    if(schema==6) for(size_t i=0;i<rich_lights;++i) {
      const size_t at=static_cast<size_t>(geometry_end)+4+i*light_stride;
      if(ReadU32LE(data,at+28)>2 || ReadU32LE(data,at+80)>1) return false;
      for(size_t axis=0;axis<3;++axis) {
        double length=0;
        for(size_t j=0;j<3;++j) {
          const float n=Float(data,at+32+axis*12+j*4);
          if(!std::isfinite(n)) return false;
          length+=static_cast<double>(n)*n;
        }
        if(length<.999 || length>1.001) return false;
      }
      const float width=Float(data,at+68),height=Float(data,at+72),spread=Float(data,at+76);
      if(!(width>0 && width<=1e6f && height>0 && height<=1e6f && spread>=0 && spread<=3.141593f)) return false;
    }
    if(ReadU32LE(data,static_cast<size_t>(rich_end)-4)>1) return false;
    if(schema>=4) {
      if(rich_end+4>data.size()) return false;
      material_count=ReadU32LE(data,static_cast<size_t>(rich_end));
      const std::uint64_t shade_start=rich_end+4+static_cast<std::uint64_t>(material_count)*material_stride;
      if(!material_count || material_count>4096 || shade_start+static_cast<std::uint64_t>(triangles)*44!=data.size()) return false;
      for(size_t i=0;i<material_count;++i) for(size_t j=0;j<6;++j) {
        const float v=Float(data,static_cast<size_t>(rich_end)+4+i*material_stride+color_offset+j*4);
        if(!std::isfinite(v) || v<0 || v>(j<3?1.f:1e9f)) return false;
      }
      if(schema>=5) for(size_t i=0;i<material_count;++i) {
        const size_t at=static_cast<size_t>(rich_end)+4+i*material_stride;
        if(ReadU32LE(data,at)>1) return false;
        for(size_t j=0;j<6;++j) {
          const float v=Float(data,at+28+j*4);
          if(!std::isfinite(v) || (j==2 ? (v<1 || v>100) : (v<0 || v>1))) return false;
        }
      }
      for(size_t i=0;i<triangles;++i) {
        const size_t at=static_cast<size_t>(shade_start)+i*44;
        if(ReadU32LE(data,at)>=material_count || ReadU32LE(data,at+4)>1) return false;
        for(size_t corner=0;corner<3;++corner) {
          double length=0;
          for(size_t j=0;j<3;++j) {
            const float n=Float(data,at+8+corner*12+j*4);
            if(!std::isfinite(n) || std::abs(n)>1e9f) return false;
            length+=static_cast<double>(n)*n;
          }
          if(ReadU32LE(data,at+4) && (length<.5 || length>1.5)) return false;
        }
      }
    }
  }
  Snapshot s;
  s.object_id = ReadU64LE(data,4);
  if (!s.object_id) return false;
  for (size_t i=0;i<12;++i) { s.camera[i] = Float(data,12+i*4); s.transform[i] = Float(data,64+i*4); }
  s.fov = Float(data,60);
  for (size_t i=0;i<3;++i) {
    s.color[i] = Float(data,112+i*4); s.light_position[i] = Float(data,124+i*4); s.light_strength[i] = Float(data,136+i*4);
    if (!std::isfinite(s.color[i]) || s.color[i]<0 || s.color[i]>1 ||
        !std::isfinite(s.light_strength[i]) || s.light_strength[i]<0 || s.light_strength[i]>1e9f) return false;
  }
  // Validate every float before allocating geometry.
  for (size_t offset=12;offset<148;offset+=4) {
    const float value=Float(data,offset);
    if (!std::isfinite(value) || std::abs(value)>1e9f) return false;
  }
  if (s.fov<=0 || s.fov>=3.14159265f || !Invertible(s.camera) || !Invertible(s.transform)) return false;
  for (size_t offset=156;offset<156ull+vertices*12ull;offset+=4) {
    const float value=Float(data,offset);
    if (!std::isfinite(value) || std::abs(value)>1e9f) return false;
  }
  const size_t index_offset=156ull+vertices*12ull;
  for (size_t offset=index_offset;offset<geometry_end;offset+=4)
    if (ReadU32LE(data,offset)>=vertices) return false;
  s.vertices.resize(vertices); s.triangles.resize(triangles);
  for (size_t i=0;i<vertices;++i) for (size_t j=0;j<3;++j) s.vertices[i][j]=Float(data,156+i*12+j*4);
  for (size_t i=0;i<triangles;++i) {
    for (size_t j=0;j<3;++j) s.triangles[i][j]=ReadU32LE(data,index_offset+i*12+j*4);
    const auto& t=s.triangles[i];
    if (t[0]==t[1] || t[1]==t[2] || t[0]==t[2]) return false;
  }
  s.lights.push_back({s.light_position,s.light_strength});
  for(size_t i=0;i<extra;++i) {
    PointLight light;
    for(size_t j=0;j<3;++j) {
      light.position[j]=Float(data,static_cast<size_t>(geometry_end)+4+i*24+j*4);
      light.strength[j]=Float(data,static_cast<size_t>(geometry_end)+16+i*24+j*4);
    }
    s.lights.push_back(light);
  }
  if(schema>=3) {
    s.lights.clear();
    for(size_t i=0;i<rich_lights;++i) {
      PointLight light;
      for(size_t j=0;j<3;++j) {
        light.position[j]=Float(data,static_cast<size_t>(geometry_end)+4+i*light_stride+j*4);
        light.strength[j]=Float(data,static_cast<size_t>(geometry_end)+16+i*light_stride+j*4);
      }
      light.radius=Float(data,static_cast<size_t>(geometry_end)+28+i*light_stride);
      if(schema==6) {
        const size_t at=static_cast<size_t>(geometry_end)+4+i*light_stride;
        light.type=ReadU32LE(data,at+28);
        for(size_t j=0;j<3;++j) {
          light.u[j]=Float(data,at+32+j*4);light.v[j]=Float(data,at+44+j*4);light.normal[j]=Float(data,at+56+j*4);
        }
        light.size_u=Float(data,at+68);light.size_v=Float(data,at+72);light.spread=Float(data,at+76);
        light.visible=ReadU32LE(data,at+80)!=0;
      }
      s.lights.push_back(light);
    }
    s.camera_projection=ReadU32LE(data,static_cast<size_t>(rich_end)-4);
    if(schema>=4) {
      s.materials.resize(material_count);
      for(size_t i=0;i<material_count;++i) {
        const size_t at=static_cast<size_t>(rich_end)+4+i*material_stride;
        auto& material=s.materials[i];
        for(size_t j=0;j<3;++j) {
          material.color[j]=Float(data,at+color_offset+j*4);
          material.emission[j]=Float(data,at+color_offset+12+j*4);
        }
        if(schema>=5) {
          material.model=ReadU32LE(data,at);
          material.roughness=Float(data,at+28); material.metallic=Float(data,at+32);
          material.ior=Float(data,at+36); material.specular=Float(data,at+40);
          material.transmission=Float(data,at+44); material.alpha=Float(data,at+48);
        }
      }
      const size_t shade_start=static_cast<size_t>(rich_end)+4+static_cast<size_t>(material_count)*material_stride;
      s.shading.resize(triangles);
      for(size_t i=0;i<triangles;++i) {
        const size_t at=shade_start+i*44;
        s.shading[i].material=ReadU32LE(data,at);
        s.shading[i].smooth=ReadU32LE(data,at+4)!=0;
        for(size_t c=0;c<3;++c) for(size_t j=0;j<3;++j)
          s.shading[i].normals[c][j]=Float(data,at+8+c*12+j*4);
      }
    }
  }
  output=std::move(s);
  return true;
}
}
