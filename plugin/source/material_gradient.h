// SPDX-License-Identifier: GPL-3.0-or-later
// Adapted from Maxon SDK2026.3 example.nodes gradientpreviewprovider.cpp
// (MAXON Computer GmbH; SDK example terms, see licenses/PROVENANCE.md).
// Public GradientSampler math only. Graph data is copied before texture jobs.
#pragma once
#include "maxon/gradientmath.h"
#include "maxon/graph_helper.h"
#include "maxon/fid.h"

// Interpolation mode ids of the Maxon gradient knot bundle. GradientSampler needs only
// T::GetId().GetHashCode() at compile time, so plain LiteralId traits are used instead
// of MAXON_ATTRIBUTE: an attribute header makes the SDK source processor generate
// module registration (register.hxx) that this plugin project is not set up for.
namespace cinecycles::ramp::ids
{
struct NONE { static constexpr maxon::LiteralId GetId() { return maxon::LiteralId("none"); } };
struct LINEAR { static constexpr maxon::LiteralId GetId() { return maxon::LiteralId("linearknot"); } };
struct SMOOTH { static constexpr maxon::LiteralId GetId() { return maxon::LiteralId("smoothknot"); } };
struct BLEND { static constexpr maxon::LiteralId GetId() { return maxon::LiteralId("blend"); } };
struct CUBIC { static constexpr maxon::LiteralId GetId() { return maxon::LiteralId("cubicknot"); } };
struct BIAS { static constexpr maxon::LiteralId GetId() { return maxon::LiteralId("cubicbias"); } };
}

namespace cinecycles::ramp
{
inline maxon::Result<void> Bake(const maxon::GraphNode& bundle,maxon::BaseArray<cinema::UChar>& bytes)
{
 iferr_scope;
 struct Knot { maxon::ColorA32 color;maxon::Float32 bias=0.5;maxon::UInt mode=0; };
 maxon::BaseArray<Knot> knots;
 maxon::SortedGradientKnots<maxon::Float32,maxon::Int32> positions;
 bundle.GetChildren([&](const maxon::GraphNode& child)->maxon::Result<maxon::Bool> {
  iferr_scope;
  if(knots.GetCount()>=64)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Color Ramp is limited to 64 knots."_s);
  const auto colorPort=child.FindChild(maxon::Id("color")) iferr_return;
  const auto positionPort=child.FindChild(maxon::Id("position")) iferr_return;
  const auto biasPort=child.FindChild(maxon::Id("bias")) iferr_return;
  const auto modePort=child.FindChild(maxon::Id("interpolation")) iferr_return;
  const auto color=colorPort.GetEffectivePortValue<maxon::ColorA>() iferr_return;
  const auto position=positionPort.GetEffectivePortValue<maxon::Float>() iferr_return;
  const auto bias=biasPort.GetEffectivePortValue<maxon::Float>() iferr_return;
  const auto mode=modePort.GetEffectivePortValue<maxon::InternedId>() iferr_return;
  if(!color || !position || !bias || !mode)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Ramp knots must evaluate to fixed color/position/bias/interpolation values."_s);
  const auto c=color.GetValueOrDefault();const auto p=position.GetValueOrDefault(),b=bias.GetValueOrDefault();
  const maxon::nodes::SampleFloat32 colorSample{maxon::ColorA32(c)};
  if(!(p>=0 && p<=1 && b>=0 && b<=1 && colorSample.w>=0 && colorSample.w<=1))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Ramp position/bias/alpha must be finite values in 0..1."_s);
  const auto m=mode.GetValueOrDefault();maxon::Bool known=false;
  for(const char* name:{"none","linearknot","smoothknot","blend","cubicknot","cubicbias"})known=known||m==maxon::Id(name);
  if(!known)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Unsupported Ramp interpolation."_s);
  positions.InsertKnot(maxon::Float32(p)) iferr_return;
  knots.Append(Knot{maxon::ColorA32(c),maxon::Float32(b),m.GetHashCode()}) iferr_return;
  return true;
 }) iferr_return;
 if(knots.IsEmpty())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Color Ramp needs at least one knot."_s);
 positions.Sort() iferr_return;
 static const maxon::GradientSampler<ids::NONE,ids::LINEAR,ids::SMOOTH,ids::BLEND,ids::CUBIC,ids::BIAS> sampler;
 bytes.Resize(256*16) iferr_return;
 for(cinema::UInt32 i=0;i<256;++i) {
  const auto value=sampler.Sample<maxon::ColorA32>(maxon::Float32(i)/255,positions,
   [&](maxon::Int32 index)->maxon::Result<maxon::ColorA32>{return knots[index].color;},
   [&](maxon::Int32 index)->maxon::Result<maxon::UInt>{return knots[index].mode;},
   [&](maxon::Int32 index)->maxon::Result<maxon::Float32>{return knots[index].bias;}) iferr_return;
  const maxon::nodes::SampleFloat32 sampled(value);
  const cinema::Float32 rgba[]={sampled.x,sampled.y,sampled.z,sampled.w};
  for(cinema::UInt32 c=0;c<4;++c) {
   if(!delta::Finite(rgba[c]))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Non-finite Ramp sample."_s);
   delta::WF(bytes.GetFirst()+i*16+c*4,c==3?(rgba[c]<0?0:(rgba[c]>1?1:rgba[c])):rgba[c]);
  }
 }
 return maxon::OK;
}
}
