// SPDX-License-Identifier: GPL-3.0-or-later
#include "shared/scene_snapshot.h"
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace cinecycles;
int checks=0;
void Require(bool value) { ++checks; if(!value) { std::cerr<<"Failed check "<<checks<<'\n'; std::exit(1); } }
int main() {
  std::vector<std::byte> valid(156+36+12);
  protocol::WriteU32LE(1,valid,0); protocol::WriteU64LE(42,valid,4);
  auto put=[&](float v,size_t offset) { protocol::WriteU32LE(std::bit_cast<std::uint32_t>(v),valid,offset); };
  for(const size_t base:{12u,64u}) { put(1,base); put(1,base+20); put(1,base+40); }
  put(0.8f,60); put(.5f,112); put(.5f,116); put(.5f,120);
  put(100,136); put(100,140); put(100,144);
  protocol::WriteU32LE(3,valid,148); protocol::WriteU32LE(1,valid,152);
  put(1,168); put(1,184);
  protocol::WriteU32LE(0,valid,192); protocol::WriteU32LE(1,valid,196); protocol::WriteU32LE(2,valid,200);
  scene::Snapshot decoded;
  Require(scene::Decode(valid,decoded)); Require(decoded.object_id==42);
  Require(decoded.vertices.size()==3 && decoded.triangles.size()==1);
  const auto reject=[&](const auto& bytes) { Require(!scene::Decode(bytes,decoded)); Require(decoded.object_id==42); };
  for(size_t i=0;i<valid.size();++i) reject(std::span<const std::byte>(valid).first(i));
  auto bad=valid; bad.push_back(std::byte{0}); reject(bad);
  for(const auto offset:{0u,148u,152u,200u}) {
    bad=valid; protocol::WriteU32LE(0xffffffff,bad,offset); reject(bad);
  }
  for(const auto offset:{12u,60u,64u,112u,124u,136u,156u}) {
    bad=valid; protocol::WriteU32LE(std::bit_cast<std::uint32_t>(std::numeric_limits<float>::quiet_NaN()),bad,offset); reject(bad);
  }
  bad=valid; protocol::WriteU64LE(0,bad,4); reject(bad);
  bad=valid; protocol::WriteU32LE(0,bad,12); reject(bad);
  bad=valid; protocol::WriteU32LE(0,bad,196); reject(bad);
  auto multi=valid;
  protocol::WriteU32LE(2,multi,0);
  multi.resize(valid.size()+28);
  protocol::WriteU32LE(1,multi,valid.size());
  auto lightFloat=[&](float value,size_t at){protocol::WriteU32LE(std::bit_cast<std::uint32_t>(value),multi,at);};
  lightFloat(2,valid.size()+4);lightFloat(3,valid.size()+8);lightFloat(-4,valid.size()+12);
  lightFloat(50,valid.size()+16);lightFloat(25,valid.size()+20);lightFloat(10,valid.size()+24);
  Require(scene::Decode(multi,decoded));Require(decoded.lights.size()==2);
  Require(decoded.lights[1].position[0]==2 && decoded.lights[1].strength[2]==10);
  for(size_t size=valid.size();size<multi.size();++size) reject(std::span<const std::byte>(multi).first(size));
  bad=multi;protocol::WriteU32LE(4096,bad,valid.size());reject(bad);
  bad=multi;protocol::WriteU32LE(0,bad,valid.size());reject(bad);
  bad=multi;protocol::WriteU32LE(std::bit_cast<std::uint32_t>(-1.f),bad,valid.size()+16);reject(bad);
  bad=multi;protocol::WriteU32LE(std::bit_cast<std::uint32_t>(std::numeric_limits<float>::infinity()),bad,valid.size()+8);reject(bad);
  Require(decoded.lights.size()==2);
  auto rich=valid;
  protocol::WriteU32LE(3,rich,0); rich.resize(valid.size()+36);
  protocol::WriteU32LE(1,rich,valid.size());
  for(size_t j=0;j<6;++j) protocol::WriteU32LE(protocol::ReadU32LE(valid,124+j*4),rich,valid.size()+4+j*4);
  protocol::WriteU32LE(std::bit_cast<std::uint32_t>(.75f),rich,valid.size()+28);
  protocol::WriteU32LE(1,rich,rich.size()-4);
  Require(scene::Decode(rich,decoded)); Require(decoded.camera_projection==1);
  Require(decoded.lights.size()==1 && decoded.lights[0].radius==.75f);
  for(size_t n=valid.size();n<rich.size();++n) reject(std::span<const std::byte>(rich).first(n));
  for(auto count:{0u,4097u,0xffffffffu}) {bad=rich;protocol::WriteU32LE(count,bad,valid.size());reject(bad);}
  for(float value:{-1.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
    bad=rich;protocol::WriteU32LE(std::bit_cast<std::uint32_t>(value),bad,valid.size()+28);reject(bad);
  }
  bad=rich;protocol::WriteU32LE(2,bad,bad.size()-4);reject(bad);
  Require(decoded.camera_projection==1 && decoded.lights[0].radius==.75f);
  // New schema4 source checks; run with the next explicitly authorized build.
  auto shaded=rich;protocol::WriteU32LE(4,shaded,0);
  const size_t richEnd=shaded.size();shaded.resize(richEnd+4+48+44);
  protocol::WriteU32LE(2,shaded,richEnd);
  auto shadeFloat=[&](float value,size_t at){protocol::WriteU32LE(std::bit_cast<std::uint32_t>(value),shaded,at);};
  shadeFloat(.8f,richEnd+4);shadeFloat(.2f,richEnd+8);shadeFloat(.1f,richEnd+12);
  shadeFloat(.1f,richEnd+28);shadeFloat(.3f,richEnd+32);shadeFloat(.8f,richEnd+36);
  shadeFloat(2.f,richEnd+40);
  const size_t surface=richEnd+52;
  protocol::WriteU32LE(1,shaded,surface);protocol::WriteU32LE(1,shaded,surface+4);
  for(size_t i=0;i<3;++i) shadeFloat(-1.f,surface+16+i*12);
  Require(scene::Decode(shaded,decoded));Require(decoded.materials.size()==2);
  Require(decoded.shading.size()==1 && decoded.shading[0].smooth && decoded.shading[0].material==1);
  Require(decoded.shading[0].normals[2][2]==-1.f && decoded.materials[1].emission[0]==2.f);
  bad=shaded;bad.pop_back();reject(bad);
  bad=shaded;protocol::WriteU32LE(2,bad,surface);reject(bad);
  bad=shaded;protocol::WriteU32LE(2,bad,surface+4);reject(bad);
  bad=shaded;protocol::WriteU32LE(0,bad,surface+16);reject(bad);
  bad=shaded;protocol::WriteU32LE(4097,bad,richEnd);reject(bad);
  Require(decoded.materials.size()==2 && decoded.shading[0].smooth);
  std::uint32_t state=123456;
  for(int i=0;i<10000;++i) {
    state=state*1664525u+1013904223u;
    const size_t size=state%256;
    std::vector<std::byte> random(size);
    for(auto& byte:random) { state=state*1664525u+1013904223u; byte=static_cast<std::byte>(state>>24); }
    reject(random);
  }
  std::cout<<checks<<" scene snapshot checks PASS\n";
}
