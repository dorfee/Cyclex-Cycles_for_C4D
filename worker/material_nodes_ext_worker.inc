// SPDX-License-Identifier: GPL-3.0-or-later
// Included in worker scene builder. All nodes are public pinned Cycles classes.
static ccl::ShaderNode *CreateExtraMaterialNode(ccl::ShaderGraph& graph,unsigned type)
{
 switch(type) {
  case d::material::PrincipledExtended:return graph.create_node<ccl::PrincipledBsdfNode>();
  case d::material::Translucent:return graph.create_node<ccl::TranslucentBsdfNode>();
  case d::material::Glass:return graph.create_node<ccl::GlassBsdfNode>();
  case d::material::Metallic:return graph.create_node<ccl::MetallicBsdfNode>();
  case d::material::Toon:return graph.create_node<ccl::ToonBsdfNode>();
  case d::material::NoiseTexture:return graph.create_node<ccl::NoiseTextureNode>();
  case d::material::VoronoiTexture:return graph.create_node<ccl::VoronoiTextureNode>();
  case d::material::ColorRamp:return graph.create_node<ccl::RGBRampNode>();
  case d::material::GradientTexture:return graph.create_node<ccl::GradientTextureNode>();
  case d::material::Displacement:return graph.create_node<ccl::DisplacementNode>(); // Object space, Bump method (Shader default)
  case d::material::ScalarMath:return graph.create_node<ccl::MathNode>();
  case d::material::VectorMath:return graph.create_node<ccl::VectorMathNode>();
  case d::material::Fresnel:return graph.create_node<ccl::FresnelNode>();
  case d::material::LayerWeight:return graph.create_node<ccl::LayerWeightNode>();
  case d::material::LightPath:return graph.create_node<ccl::LightPathNode>();
  case d::material::GeometryInfo:return graph.create_node<ccl::GeometryNode>();
  case d::material::ObjectInfo:return graph.create_node<ccl::ObjectInfoNode>();
  case d::material::VolumeOutput:return graph.create_node<ccl::AddClosureNode>(); // Closure1 -> shader output Volume
  case d::material::PrincipledVolume:return graph.create_node<ccl::PrincipledVolumeNode>();
  case d::material::VolumeScatter:return graph.create_node<ccl::ScatterVolumeNode>();
  case d::material::VolumeAbsorption:return graph.create_node<ccl::AbsorptionVolumeNode>();
  default:throw std::runtime_error("Unknown MaterialNodes extension node");
 }
}
static bool ExtraMaterialTypeMatches(ccl::ShaderNode *node,unsigned type)
{
 switch(type) {
  case d::material::PrincipledExtended:return node->type==ccl::PrincipledBsdfNode::get_node_type();
  case d::material::Translucent:return node->type==ccl::TranslucentBsdfNode::get_node_type();
  case d::material::Glass:return node->type==ccl::GlassBsdfNode::get_node_type();
  case d::material::Metallic:return node->type==ccl::MetallicBsdfNode::get_node_type();
  case d::material::Toon:return node->type==ccl::ToonBsdfNode::get_node_type();
  case d::material::NoiseTexture:return node->type==ccl::NoiseTextureNode::get_node_type();
  case d::material::VoronoiTexture:return node->type==ccl::VoronoiTextureNode::get_node_type();
  case d::material::ColorRamp:return node->type==ccl::RGBRampNode::get_node_type();
  case d::material::GradientTexture:return node->type==ccl::GradientTextureNode::get_node_type();
  case d::material::Displacement:return node->type==ccl::DisplacementNode::get_node_type();
  case d::material::ScalarMath:return node->type==ccl::MathNode::get_node_type();
  case d::material::VectorMath:return node->type==ccl::VectorMathNode::get_node_type();
  case d::material::Fresnel:return node->type==ccl::FresnelNode::get_node_type();
  case d::material::LayerWeight:return node->type==ccl::LayerWeightNode::get_node_type();
  case d::material::LightPath:return node->type==ccl::LightPathNode::get_node_type();
  case d::material::GeometryInfo:return node->type==ccl::GeometryNode::get_node_type();
  case d::material::ObjectInfo:return node->type==ccl::ObjectInfoNode::get_node_type();
  case d::material::VolumeOutput:return node->type==ccl::AddClosureNode::get_node_type();
  case d::material::PrincipledVolume:return node->type==ccl::PrincipledVolumeNode::get_node_type();
  case d::material::VolumeScatter:return node->type==ccl::ScatterVolumeNode::get_node_type();
  case d::material::VolumeAbsorption:return node->type==ccl::AbsorptionVolumeNode::get_node_type();
  default:return false;
 }
}
// Wire order follows the Blender UI (Linear..Radial), not the Cycles enum order.
static constexpr ccl::NodeGradientType kGradientTypes[]={ccl::NODE_BLEND_LINEAR,ccl::NODE_BLEND_QUADRATIC,ccl::NODE_BLEND_EASING,
 ccl::NODE_BLEND_DIAGONAL,ccl::NODE_BLEND_SPHERICAL,ccl::NODE_BLEND_QUADRATIC_SPHERE,ccl::NODE_BLEND_RADIAL};
// Displacement method is a ccl::Shader property, not a DisplacementNode socket. The
// canonical (editable) node keeps the authored word here; submitted clones do not need it.
static std::unordered_map<const ccl::ShaderNode*,unsigned>& DisplacementMethods(){static std::unordered_map<const ccl::ShaderNode*,unsigned> m;return m;}
static ccl::DisplacementMethod DisplacementMethodOf(const ccl::ShaderNode *node)
{
 const auto found=DisplacementMethods().find(node);
 const unsigned v=found==DisplacementMethods().end()?0u:found->second;
 return v==1?ccl::DISPLACE_TRUE:(v==2?ccl::DISPLACE_BOTH:ccl::DISPLACE_BUMP);
}
static void SetExtraWord(ccl::ShaderNode *node,unsigned type,unsigned socket,unsigned value)
{
 if(type==d::material::PrincipledExtended&&socket==23) {
  const ccl::ClosureType modes[]={ccl::CLOSURE_BSSRDF_BURLEY_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_SKIN_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_LEGACY_ID};
  static_cast<ccl::PrincipledBsdfNode*>(node)->set_subsurface_method(modes[value]);return;
 }
 if(type==d::material::Toon){static_cast<ccl::ToonBsdfNode*>(node)->set_component(value?ccl::CLOSURE_BSDF_GLOSSY_TOON_ID:ccl::CLOSURE_BSDF_DIFFUSE_TOON_ID);return;}
 if(type==d::material::Metallic){static_cast<ccl::MetallicBsdfNode*>(node)->set_fresnel_type(value?ccl::CLOSURE_BSDF_PHYSICAL_CONDUCTOR:ccl::CLOSURE_BSDF_F82_CONDUCTOR);return;}
 if(type==d::material::NoiseTexture){static_cast<ccl::NoiseTextureNode*>(node)->set_use_normalize(value!=0);return;}
 if(type==d::material::ColorRamp){static_cast<ccl::RGBRampNode*>(node)->set_interpolate(value!=0);return;}
 if(type==d::material::GradientTexture){static_cast<ccl::GradientTextureNode*>(node)->set_gradient_type(kGradientTypes[value]);return;}
 if(type==d::material::Displacement&&socket==4){DisplacementMethods()[node]=value;return;}
 if(type==d::material::ScalarMath){auto *math=static_cast<ccl::MathNode*>(node);if(socket==4)math->set_math_type(ccl::NodeMathType(value));else math->set_use_clamp(value!=0);return;}
 if(type==d::material::VectorMath){static_cast<ccl::VectorMathNode*>(node)->set_math_type(ccl::NodeVectorMathType(value));return;}
 throw std::runtime_error("Unknown MaterialNodes word parameter");
}
static unsigned GetExtraWord(ccl::ShaderNode *node,unsigned type,unsigned socket)
{
 if(type==d::material::PrincipledExtended&&socket==23) {
  const ccl::ClosureType modes[]={ccl::CLOSURE_BSSRDF_BURLEY_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_SKIN_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_LEGACY_ID};
  const auto value=static_cast<ccl::PrincipledBsdfNode*>(node)->get_subsurface_method();
  for(unsigned i=0;i<4;++i)if(modes[i]==value)return i;
  throw std::runtime_error("Unexpected native subsurface method");
 }
 if(type==d::material::Toon)return static_cast<ccl::ToonBsdfNode*>(node)->get_component()==ccl::CLOSURE_BSDF_GLOSSY_TOON_ID?1:0;
 if(type==d::material::Metallic)return static_cast<ccl::MetallicBsdfNode*>(node)->get_fresnel_type()==ccl::CLOSURE_BSDF_PHYSICAL_CONDUCTOR?1:0;
 if(type==d::material::NoiseTexture)return static_cast<ccl::NoiseTextureNode*>(node)->get_use_normalize()?1:0;
 if(type==d::material::ColorRamp)return static_cast<ccl::RGBRampNode*>(node)->get_interpolate()?1:0;
 if(type==d::material::GradientTexture){const auto value=static_cast<ccl::GradientTextureNode*>(node)->get_gradient_type();for(unsigned i=0;i<7;++i)if(kGradientTypes[i]==value)return i;throw std::runtime_error("Unexpected native gradient type");}
 if(type==d::material::Displacement&&socket==4){const auto found=DisplacementMethods().find(node);return found==DisplacementMethods().end()?0u:found->second;}
 if(type==d::material::ScalarMath){const auto *math=static_cast<ccl::MathNode*>(node);return socket==4?unsigned(math->get_math_type()):(math->get_use_clamp()?1u:0u);}
 if(type==d::material::VectorMath)return unsigned(static_cast<ccl::VectorMathNode*>(node)->get_math_type());
 throw std::runtime_error("Unknown MaterialNodes word parameter");
}
static void SetRampTable(ccl::ShaderNode *node,const unsigned char *p)
{
 ccl::array<ccl::packed_float3> colors;ccl::array<float> alpha;
 colors.resize(d::material::kRampSamples);alpha.resize(d::material::kRampSamples);
 for(unsigned i=0;i<d::material::kRampSamples;++i){colors[i]=ccl::make_float3(d::RF(p+i*16),d::RF(p+i*16+4),d::RF(p+i*16+8));alpha[i]=d::RF(p+i*16+12);}
 auto *ramp=static_cast<ccl::RGBRampNode*>(node);ramp->set_ramp(colors);ramp->set_ramp_alpha(alpha);
}
static d::Bytes GetRampTable(ccl::ShaderNode *node)
{
 const auto *ramp=static_cast<ccl::RGBRampNode*>(node);const auto& colors=ramp->get_ramp();const auto& alpha=ramp->get_ramp_alpha();
 if(colors.size()!=d::material::kRampSamples||alpha.size()!=colors.size())throw std::runtime_error("Native ramp table size changed");
 d::Bytes data(d::material::kRampBytes);
 for(unsigned i=0;i<d::material::kRampSamples;++i){d::WF(data.data()+i*16,colors[i].x);d::WF(data.data()+i*16+4,colors[i].y);d::WF(data.data()+i*16+8,colors[i].z);d::WF(data.data()+i*16+12,alpha[i]);}
 return data;
}
