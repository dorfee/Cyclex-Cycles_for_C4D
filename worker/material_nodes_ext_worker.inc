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
  case d::material::Displacement:return graph.create_node<ccl::DisplacementNode>(); // Space word sets Object/World
  case d::material::VectorDisplacement:return graph.create_node<ccl::VectorDisplacementNode>(); // default UV tangents (empty attribute)
  case d::material::DisplacementOutput:{ // Pass-through Vector1 -> shader output Displacement; method word lives on this root
   auto *root=graph.create_node<ccl::VectorMathNode>();root->set_math_type(ccl::NODE_VECTOR_MATH_ADD);root->set_vector2(ccl::zero_float3());return root;}
  case d::material::ScalarMath:return graph.create_node<ccl::MathNode>();
  case d::material::VectorMath:return graph.create_node<ccl::VectorMathNode>();
  case d::material::Fresnel:return graph.create_node<ccl::FresnelNode>();
  case d::material::LayerWeight:return graph.create_node<ccl::LayerWeightNode>();
  case d::material::LightPath:return graph.create_node<ccl::LightPathNode>();
  case d::material::GeometryInfo:return graph.create_node<ccl::GeometryNode>();
  case d::material::ObjectInfo:return graph.create_node<ccl::ObjectInfoNode>();
  case d::material::VolumeOutput:return graph.create_node<ccl::AddClosureNode>(); // Closure1 -> shader output Volume
  case d::material::PrincipledVolume:{ // Blender node defaults: read "density"/"temperature" grids when the object has them (V2)
   auto *volume=graph.create_node<ccl::PrincipledVolumeNode>();
   volume->set_density_attribute(ccl::ustring("density"));volume->set_temperature_attribute(ccl::ustring("temperature"));return volume;}
  case d::material::VolumeScatter:return graph.create_node<ccl::ScatterVolumeNode>();
  case d::material::VolumeAbsorption:return graph.create_node<ccl::AbsorptionVolumeNode>();
  case d::material::PrincipledHair:return graph.create_node<ccl::PrincipledHairBsdfNode>();
  case d::material::HairInfo:return graph.create_node<ccl::HairInfoNode>();
  case d::material::StrandColor:{auto *attribute=graph.create_node<ccl::AttributeNode>();attribute->set_attribute(ccl::ustring("cyclex_hair_color"));return attribute;}
  case d::material::HairBsdf:return graph.create_node<ccl::HairBsdfNode>();
  case d::material::VolumeAttribute:{auto *attribute=graph.create_node<ccl::AttributeNode>();attribute->set_attribute(ccl::ustring("density"));return attribute;} // grid word sets the name
  case d::material::ImageTextureProjected:return graph.create_node<ccl::ImageTextureNode>();
  case d::material::VectorTransform:return graph.create_node<ccl::VectorTransformNode>();
  case d::material::TextureCoordinate:return graph.create_node<ccl::TextureCoordinateNode>();
  case d::material::SeparateXYZ:return graph.create_node<ccl::SeparateXYZNode>();
  case d::material::CombineXYZ:return graph.create_node<ccl::CombineXYZNode>();
  case d::material::MappingTyped:return graph.create_node<ccl::MappingNode>();
  case d::material::CheckerTexture:return graph.create_node<ccl::CheckerTextureNode>();
  case d::material::WaveTexture:return graph.create_node<ccl::WaveTextureNode>();
  case d::material::MagicTexture:return graph.create_node<ccl::MagicTextureNode>();
  case d::material::BrickTexture:return graph.create_node<ccl::BrickTextureNode>();
  case d::material::WhiteNoiseTexture:return graph.create_node<ccl::WhiteNoiseTextureNode>();
  case d::material::GaborTexture:return graph.create_node<ccl::GaborTextureNode>();
  case d::material::Wireframe:return graph.create_node<ccl::WireframeNode>();
  case d::material::HueSaturation:return graph.create_node<ccl::HSVNode>();
  case d::material::BrightContrast:return graph.create_node<ccl::BrightContrastNode>();
  case d::material::GammaNode:return graph.create_node<ccl::GammaNode>();
  case d::material::InvertNode:return graph.create_node<ccl::InvertNode>();
  case d::material::MapRange:return graph.create_node<ccl::MapRangeNode>();
  case d::material::ClampNode:return graph.create_node<ccl::ClampNode>();
  case d::material::SeparateColor:return graph.create_node<ccl::SeparateColorNode>();
  case d::material::CombineColor:return graph.create_node<ccl::CombineColorNode>();
  case d::material::AmbientOcclusion:return graph.create_node<ccl::AmbientOcclusionNode>();
  case d::material::Bevel:return graph.create_node<ccl::BevelNode>();
  case d::material::DiffuseBsdf:return graph.create_node<ccl::DiffuseBsdfNode>();
  case d::material::GlossyBsdf:return graph.create_node<ccl::GlossyBsdfNode>();
  case d::material::Holdout:return graph.create_node<ccl::HoldoutNode>();
  case d::material::VertexAttribute:case d::material::ColorAttribute:return graph.create_node<ccl::AttributeNode>(); // name parameter sets the attribute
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
  case d::material::VectorDisplacement:return node->type==ccl::VectorDisplacementNode::get_node_type();
  case d::material::DisplacementOutput:return node->type==ccl::VectorMathNode::get_node_type() && static_cast<ccl::VectorMathNode*>(node)->get_math_type()==ccl::NODE_VECTOR_MATH_ADD;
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
  case d::material::PrincipledHair:return node->type==ccl::PrincipledHairBsdfNode::get_node_type();
  case d::material::HairInfo:return node->type==ccl::HairInfoNode::get_node_type();
  case d::material::StrandColor:return node->type==ccl::AttributeNode::get_node_type();
  case d::material::HairBsdf:return node->type==ccl::HairBsdfNode::get_node_type();
  case d::material::VolumeAttribute:return node->type==ccl::AttributeNode::get_node_type();
  case d::material::ImageTextureProjected:return node->type==ccl::ImageTextureNode::get_node_type();
  case d::material::VectorTransform:return node->type==ccl::VectorTransformNode::get_node_type();
  case d::material::TextureCoordinate:return node->type==ccl::TextureCoordinateNode::get_node_type();
  case d::material::SeparateXYZ:return node->type==ccl::SeparateXYZNode::get_node_type();
  case d::material::CombineXYZ:return node->type==ccl::CombineXYZNode::get_node_type();
  case d::material::MappingTyped:return node->type==ccl::MappingNode::get_node_type();
  case d::material::CheckerTexture:return node->type==ccl::CheckerTextureNode::get_node_type();
  case d::material::WaveTexture:return node->type==ccl::WaveTextureNode::get_node_type();
  case d::material::MagicTexture:return node->type==ccl::MagicTextureNode::get_node_type();
  case d::material::BrickTexture:return node->type==ccl::BrickTextureNode::get_node_type();
  case d::material::WhiteNoiseTexture:return node->type==ccl::WhiteNoiseTextureNode::get_node_type();
  case d::material::GaborTexture:return node->type==ccl::GaborTextureNode::get_node_type();
  case d::material::Wireframe:return node->type==ccl::WireframeNode::get_node_type();
  case d::material::HueSaturation:return node->type==ccl::HSVNode::get_node_type();
  case d::material::BrightContrast:return node->type==ccl::BrightContrastNode::get_node_type();
  case d::material::GammaNode:return node->type==ccl::GammaNode::get_node_type();
  case d::material::InvertNode:return node->type==ccl::InvertNode::get_node_type();
  case d::material::MapRange:return node->type==ccl::MapRangeNode::get_node_type();
  case d::material::ClampNode:return node->type==ccl::ClampNode::get_node_type();
  case d::material::SeparateColor:return node->type==ccl::SeparateColorNode::get_node_type();
  case d::material::CombineColor:return node->type==ccl::CombineColorNode::get_node_type();
  case d::material::AmbientOcclusion:return node->type==ccl::AmbientOcclusionNode::get_node_type();
  case d::material::Bevel:return node->type==ccl::BevelNode::get_node_type();
  case d::material::DiffuseBsdf:return node->type==ccl::DiffuseBsdfNode::get_node_type();
  case d::material::GlossyBsdf:return node->type==ccl::GlossyBsdfNode::get_node_type();
  case d::material::Holdout:return node->type==ccl::HoldoutNode::get_node_type();
  case d::material::VertexAttribute:case d::material::ColorAttribute:return node->type==ccl::AttributeNode::get_node_type();
  default:return false;
 }
}
// Wire order follows the Blender UI (Linear..Radial), not the Cycles enum order.
static constexpr ccl::NodeGradientType kGradientTypes[]={ccl::NODE_BLEND_LINEAR,ccl::NODE_BLEND_QUADRATIC,ccl::NODE_BLEND_EASING,
 ccl::NODE_BLEND_DIAGONAL,ccl::NODE_BLEND_SPHERICAL,ccl::NODE_BLEND_QUADRATIC_SPHERE,ccl::NODE_BLEND_RADIAL};
// Wire orders of the procedural enums (material_nodes_ext_wire.inc); fBM first as in Cyclex UI.
static constexpr ccl::NodeNoiseType kNoiseTypes[]={ccl::NODE_NOISE_FBM,ccl::NODE_NOISE_MULTIFRACTAL,ccl::NODE_NOISE_HYBRID_MULTIFRACTAL,
 ccl::NODE_NOISE_RIDGED_MULTIFRACTAL,ccl::NODE_NOISE_HETERO_TERRAIN};
static constexpr ccl::NodeVoronoiFeature kVoronoiFeatures[]={ccl::NODE_VORONOI_F1,ccl::NODE_VORONOI_F2,ccl::NODE_VORONOI_SMOOTH_F1,
 ccl::NODE_VORONOI_DISTANCE_TO_EDGE,ccl::NODE_VORONOI_N_SPHERE_RADIUS};
static constexpr ccl::NodeVoronoiDistanceMetric kVoronoiMetrics[]={ccl::NODE_VORONOI_EUCLIDEAN,ccl::NODE_VORONOI_MANHATTAN,
 ccl::NODE_VORONOI_CHEBYCHEV,ccl::NODE_VORONOI_MINKOWSKI};
static constexpr ccl::NodeWaveBandsDirection kWaveBands[]={ccl::NODE_WAVE_BANDS_DIRECTION_X,ccl::NODE_WAVE_BANDS_DIRECTION_Y,
 ccl::NODE_WAVE_BANDS_DIRECTION_Z,ccl::NODE_WAVE_BANDS_DIRECTION_DIAGONAL};
static constexpr ccl::NodeWaveRingsDirection kWaveRings[]={ccl::NODE_WAVE_RINGS_DIRECTION_X,ccl::NODE_WAVE_RINGS_DIRECTION_Y,
 ccl::NODE_WAVE_RINGS_DIRECTION_Z,ccl::NODE_WAVE_RINGS_DIRECTION_SPHERICAL};
static constexpr ccl::NodeWaveProfile kWaveProfiles[]={ccl::NODE_WAVE_PROFILE_SIN,ccl::NODE_WAVE_PROFILE_SAW,ccl::NODE_WAVE_PROFILE_TRI};
// Glossy distribution wire order (Blender UI): Beckmann, GGX, Ashikhmin-Shirley, Multiscatter GGX.
static constexpr ccl::ClosureType kGlossyDistributions[]={ccl::CLOSURE_BSDF_MICROFACET_BECKMANN_ID,ccl::CLOSURE_BSDF_MICROFACET_GGX_ID,
 ccl::CLOSURE_BSDF_ASHIKHMIN_SHIRLEY_ID,ccl::CLOSURE_BSDF_MICROFACET_MULTI_GGX_ID};
static constexpr ccl::NodeNormalMapSpace kVectorDisplacementSpaces[]={ccl::NODE_NORMAL_MAP_TANGENT,ccl::NODE_NORMAL_MAP_OBJECT,ccl::NODE_NORMAL_MAP_WORLD};
template<class T,unsigned N> static unsigned EnumIndex(const T (&values)[N],T value)
{
 for(unsigned i=0;i<N;++i)if(values[i]==value)return i;
 throw std::runtime_error("Unexpected native procedural texture option");
}
// Brick Offset/Squash are float node properties, not input sockets (InputType Invalid).
static bool SetExtraProperty(ccl::ShaderNode *node,unsigned type,unsigned socket,float value)
{
 if(type!=d::material::BrickTexture || (socket!=11 && socket!=13))return false;
 auto *brick=static_cast<ccl::BrickTextureNode*>(node);
 if(socket==11)brick->set_offset(value);else brick->set_squash(value);
 return true;
}
static bool GetExtraProperty(ccl::ShaderNode *node,unsigned type,unsigned socket,float& value)
{
 if(type!=d::material::BrickTexture || (socket!=11 && socket!=13))return false;
 const auto *brick=static_cast<const ccl::BrickTextureNode*>(node);
 value=socket==11?brick->get_offset():brick->get_squash();
 return true;
}
// Displacement method is a ccl::Shader property, not a node socket. The canonical (editable)
// DisplacementOutput root keeps the authored word here; submitted clones do not need it.
static std::unordered_map<const ccl::ShaderNode*,unsigned>& DisplacementMethods(){static std::unordered_map<const ccl::ShaderNode*,unsigned> m;return m;}
static ccl::DisplacementMethod DisplacementMethodOf(const ccl::ShaderNode *node)
{
 const auto found=DisplacementMethods().find(node);
 const unsigned v=found==DisplacementMethods().end()?0u:found->second;
 return v==1?ccl::DISPLACE_TRUE:(v==2?ccl::DISPLACE_BOTH:ccl::DISPLACE_BUMP);
}
// Volume Attribute grid word -> Cycles volume attribute (Blender grid names, ATTR_STD_VOLUME_*).
static constexpr const char *kVolumeGrids[]={"density","color","flame","heat","temperature","velocity"};
static void SetExtraWord(ccl::ShaderNode *node,unsigned type,unsigned socket,unsigned value)
{
 if(type==d::material::PrincipledExtended&&socket==23) {
  const ccl::ClosureType modes[]={ccl::CLOSURE_BSSRDF_BURLEY_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_SKIN_ID,ccl::CLOSURE_BSSRDF_RANDOM_WALK_LEGACY_ID};
  static_cast<ccl::PrincipledBsdfNode*>(node)->set_subsurface_method(modes[value]);return;
 }

 if(type==d::material::PrincipledHair){auto *hair=static_cast<ccl::PrincipledHairBsdfNode*>(node);
  if(socket==17){const ccl::NodePrincipledHairParametrization p[]={ccl::NODE_PRINCIPLED_HAIR_REFLECTANCE,ccl::NODE_PRINCIPLED_HAIR_PIGMENT_CONCENTRATION,ccl::NODE_PRINCIPLED_HAIR_DIRECT_ABSORPTION};hair->set_parametrization(p[value]);}
  else hair->set_model(value?ccl::NODE_PRINCIPLED_HAIR_HUANG:ccl::NODE_PRINCIPLED_HAIR_CHIANG);
  return;}

 if(type==d::material::VolumeAttribute){static_cast<ccl::AttributeNode*>(node)->set_attribute(ccl::ustring(kVolumeGrids[value]));return;}
 if(type==d::material::VectorTransform){auto *transform=static_cast<ccl::VectorTransformNode*>(node);
  if(socket==1){const ccl::NodeVectorTransformType values[]={ccl::NODE_VECTOR_TRANSFORM_TYPE_POINT,ccl::NODE_VECTOR_TRANSFORM_TYPE_VECTOR,ccl::NODE_VECTOR_TRANSFORM_TYPE_NORMAL};transform->set_transform_type(values[value]);}
  else {const ccl::NodeVectorTransformConvertSpace values[]={ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_WORLD,ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_OBJECT,ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_CAMERA};if(socket==2)transform->set_convert_from(values[value]);else transform->set_convert_to(values[value]);}return;}
 if(type==d::material::MappingTyped){const ccl::NodeMappingType values[]={ccl::NODE_MAPPING_TYPE_POINT,ccl::NODE_MAPPING_TYPE_TEXTURE,ccl::NODE_MAPPING_TYPE_VECTOR,ccl::NODE_MAPPING_TYPE_NORMAL};static_cast<ccl::MappingNode*>(node)->set_mapping_type(values[value]);return;}
 if(type==d::material::HairBsdf){static_cast<ccl::HairBsdfNode*>(node)->set_component(value?ccl::CLOSURE_BSDF_HAIR_TRANSMISSION_ID:ccl::CLOSURE_BSDF_HAIR_REFLECTION_ID);return;}
 if(type==d::material::Toon){static_cast<ccl::ToonBsdfNode*>(node)->set_component(value?ccl::CLOSURE_BSDF_GLOSSY_TOON_ID:ccl::CLOSURE_BSDF_DIFFUSE_TOON_ID);return;}
 if(type==d::material::Metallic){static_cast<ccl::MetallicBsdfNode*>(node)->set_fresnel_type(value?ccl::CLOSURE_BSDF_PHYSICAL_CONDUCTOR:ccl::CLOSURE_BSDF_F82_CONDUCTOR);return;}
 if(type==d::material::NoiseTexture){auto *noise=static_cast<ccl::NoiseTextureNode*>(node);
  if(socket==7)noise->set_use_normalize(value!=0);else if(socket==8)noise->set_dimensions(int(value)+1);else noise->set_type(kNoiseTypes[value]);return;}
 if(type==d::material::VoronoiTexture){auto *voronoi=static_cast<ccl::VoronoiTextureNode*>(node);
  if(socket==7)voronoi->set_dimensions(int(value)+1);else if(socket==8)voronoi->set_feature(kVoronoiFeatures[value]);
  else if(socket==9)voronoi->set_metric(kVoronoiMetrics[value]);else voronoi->set_use_normalize(value!=0);return;}
 if(type==d::material::WaveTexture){auto *wave=static_cast<ccl::WaveTextureNode*>(node);
  if(socket==8)wave->set_wave_type(value?ccl::NODE_WAVE_RINGS:ccl::NODE_WAVE_BANDS);else if(socket==9)wave->set_bands_direction(kWaveBands[value]);
  else if(socket==10)wave->set_rings_direction(kWaveRings[value]);else wave->set_profile(kWaveProfiles[value]);return;}
 if(type==d::material::MagicTexture){static_cast<ccl::MagicTextureNode*>(node)->set_depth(int(value));return;}
 if(type==d::material::BrickTexture){auto *brick=static_cast<ccl::BrickTextureNode*>(node);if(socket==12)brick->set_offset_frequency(int(value));else brick->set_squash_frequency(int(value));return;}
 if(type==d::material::WhiteNoiseTexture){static_cast<ccl::WhiteNoiseTextureNode*>(node)->set_dimensions(int(value)+1);return;}
 if(type==d::material::GaborTexture){static_cast<ccl::GaborTextureNode*>(node)->set_type(value?ccl::NODE_GABOR_TYPE_3D:ccl::NODE_GABOR_TYPE_2D);return;}
 if(type==d::material::ColorRamp){static_cast<ccl::RGBRampNode*>(node)->set_interpolate(value!=0);return;}
 if(type==d::material::GradientTexture){static_cast<ccl::GradientTextureNode*>(node)->set_gradient_type(kGradientTypes[value]);return;}
 if(type==d::material::DisplacementOutput&&socket==2){DisplacementMethods()[node]=value;return;}
 if(type==d::material::Displacement){static_cast<ccl::DisplacementNode*>(node)->set_space(value?ccl::NODE_NORMAL_MAP_WORLD:ccl::NODE_NORMAL_MAP_OBJECT);return;}
 if(type==d::material::VectorDisplacement){static_cast<ccl::VectorDisplacementNode*>(node)->set_space(kVectorDisplacementSpaces[value]);return;}
 if(type==d::material::ScalarMath){auto *math=static_cast<ccl::MathNode*>(node);if(socket==4)math->set_math_type(ccl::NodeMathType(value));else math->set_use_clamp(value!=0);return;}
 if(type==d::material::VectorMath){static_cast<ccl::VectorMathNode*>(node)->set_math_type(ccl::NodeVectorMathType(value));return;}
 if(type==d::material::Wireframe){static_cast<ccl::WireframeNode*>(node)->set_use_pixel_size(value!=0);return;}
 if(type==d::material::MapRange){auto *range=static_cast<ccl::MapRangeNode*>(node);if(socket==7)range->set_range_type(ccl::NodeMapRangeType(value));else range->set_clamp(value!=0);return;}
 if(type==d::material::ClampNode){static_cast<ccl::ClampNode*>(node)->set_clamp_type(ccl::NodeClampType(value));return;}
 if(type==d::material::SeparateColor){static_cast<ccl::SeparateColorNode*>(node)->set_color_type(ccl::NodeCombSepColorType(value));return;}
 if(type==d::material::CombineColor){static_cast<ccl::CombineColorNode*>(node)->set_color_type(ccl::NodeCombSepColorType(value));return;}
 if(type==d::material::AmbientOcclusion){auto *ao=static_cast<ccl::AmbientOcclusionNode*>(node);
  if(socket==4)ao->set_samples(int(value));else if(socket==5)ao->set_inside(value!=0);else ao->set_only_local(value!=0);return;}
 if(type==d::material::Bevel){static_cast<ccl::BevelNode*>(node)->set_samples(int(value));return;}
 if(type==d::material::GlossyBsdf){static_cast<ccl::GlossyBsdfNode*>(node)->set_distribution(kGlossyDistributions[value]);return;}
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

 if(type==d::material::PrincipledHair){const auto *hair=static_cast<ccl::PrincipledHairBsdfNode*>(node);
  if(socket==17){const auto v=hair->get_parametrization();return v==ccl::NODE_PRINCIPLED_HAIR_REFLECTANCE?0u:(v==ccl::NODE_PRINCIPLED_HAIR_PIGMENT_CONCENTRATION?1u:2u);}
  return hair->get_model()==ccl::NODE_PRINCIPLED_HAIR_HUANG?1u:0u;}

 if(type==d::material::VolumeAttribute){const ccl::ustring name=static_cast<ccl::AttributeNode*>(node)->get_attribute();for(unsigned i=0;i<6;++i)if(name==kVolumeGrids[i])return i;throw std::runtime_error("Unexpected volume attribute name");}
 if(type==d::material::VectorTransform){const auto *transform=static_cast<const ccl::VectorTransformNode*>(node);
  if(socket==1){const ccl::NodeVectorTransformType values[]={ccl::NODE_VECTOR_TRANSFORM_TYPE_POINT,ccl::NODE_VECTOR_TRANSFORM_TYPE_VECTOR,ccl::NODE_VECTOR_TRANSFORM_TYPE_NORMAL};for(unsigned i=0;i<3;++i)if(transform->get_transform_type()==values[i])return i;}
  else {const ccl::NodeVectorTransformConvertSpace values[]={ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_WORLD,ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_OBJECT,ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_CAMERA};const auto actual=socket==2?transform->get_convert_from():transform->get_convert_to();for(unsigned i=0;i<3;++i)if(actual==values[i])return i;}throw std::runtime_error("Unexpected native vector transform option");}
 if(type==d::material::MappingTyped){const auto actual=static_cast<const ccl::MappingNode*>(node)->get_mapping_type();const ccl::NodeMappingType values[]={ccl::NODE_MAPPING_TYPE_POINT,ccl::NODE_MAPPING_TYPE_TEXTURE,ccl::NODE_MAPPING_TYPE_VECTOR,ccl::NODE_MAPPING_TYPE_NORMAL};for(unsigned i=0;i<4;++i)if(actual==values[i])return i;throw std::runtime_error("Unexpected native mapping type");}
 if(type==d::material::HairBsdf)return static_cast<ccl::HairBsdfNode*>(node)->get_component()==ccl::CLOSURE_BSDF_HAIR_TRANSMISSION_ID?1u:0u;
 if(type==d::material::Toon)return static_cast<ccl::ToonBsdfNode*>(node)->get_component()==ccl::CLOSURE_BSDF_GLOSSY_TOON_ID?1:0;
 if(type==d::material::Metallic)return static_cast<ccl::MetallicBsdfNode*>(node)->get_fresnel_type()==ccl::CLOSURE_BSDF_PHYSICAL_CONDUCTOR?1:0;
 if(type==d::material::NoiseTexture){const auto *noise=static_cast<const ccl::NoiseTextureNode*>(node);
  if(socket==7)return noise->get_use_normalize()?1:0;if(socket==8)return unsigned(noise->get_dimensions()-1);return EnumIndex(kNoiseTypes,noise->get_type());}
 if(type==d::material::VoronoiTexture){const auto *voronoi=static_cast<const ccl::VoronoiTextureNode*>(node);
  if(socket==7)return unsigned(voronoi->get_dimensions()-1);if(socket==8)return EnumIndex(kVoronoiFeatures,voronoi->get_feature());
  if(socket==9)return EnumIndex(kVoronoiMetrics,voronoi->get_metric());return voronoi->get_use_normalize()?1:0;}
 if(type==d::material::WaveTexture){const auto *wave=static_cast<const ccl::WaveTextureNode*>(node);
  if(socket==8)return wave->get_wave_type()==ccl::NODE_WAVE_RINGS?1:0;if(socket==9)return EnumIndex(kWaveBands,wave->get_bands_direction());
  if(socket==10)return EnumIndex(kWaveRings,wave->get_rings_direction());return EnumIndex(kWaveProfiles,wave->get_profile());}
 if(type==d::material::MagicTexture)return unsigned(static_cast<const ccl::MagicTextureNode*>(node)->get_depth());
 if(type==d::material::BrickTexture){const auto *brick=static_cast<const ccl::BrickTextureNode*>(node);return unsigned(socket==12?brick->get_offset_frequency():brick->get_squash_frequency());}
 if(type==d::material::WhiteNoiseTexture)return unsigned(static_cast<const ccl::WhiteNoiseTextureNode*>(node)->get_dimensions()-1);
 if(type==d::material::GaborTexture)return static_cast<const ccl::GaborTextureNode*>(node)->get_type()==ccl::NODE_GABOR_TYPE_3D?1:0;
 if(type==d::material::ColorRamp)return static_cast<ccl::RGBRampNode*>(node)->get_interpolate()?1:0;
 if(type==d::material::GradientTexture){const auto value=static_cast<ccl::GradientTextureNode*>(node)->get_gradient_type();for(unsigned i=0;i<7;++i)if(kGradientTypes[i]==value)return i;throw std::runtime_error("Unexpected native gradient type");}
 if(type==d::material::DisplacementOutput&&socket==2){const auto found=DisplacementMethods().find(node);return found==DisplacementMethods().end()?0u:found->second;}
 if(type==d::material::Displacement)return static_cast<const ccl::DisplacementNode*>(node)->get_space()==ccl::NODE_NORMAL_MAP_WORLD?1u:0u;
 if(type==d::material::VectorDisplacement)return EnumIndex(kVectorDisplacementSpaces,static_cast<const ccl::VectorDisplacementNode*>(node)->get_space());
 if(type==d::material::ScalarMath){const auto *math=static_cast<ccl::MathNode*>(node);return socket==4?unsigned(math->get_math_type()):(math->get_use_clamp()?1u:0u);}
 if(type==d::material::VectorMath)return unsigned(static_cast<ccl::VectorMathNode*>(node)->get_math_type());
 if(type==d::material::Wireframe)return static_cast<const ccl::WireframeNode*>(node)->get_use_pixel_size()?1u:0u;
 if(type==d::material::MapRange){const auto *range=static_cast<const ccl::MapRangeNode*>(node);return socket==7?unsigned(range->get_range_type()):(range->get_clamp()?1u:0u);}
 if(type==d::material::ClampNode)return unsigned(static_cast<const ccl::ClampNode*>(node)->get_clamp_type());
 if(type==d::material::SeparateColor)return unsigned(static_cast<const ccl::SeparateColorNode*>(node)->get_color_type());
 if(type==d::material::CombineColor)return unsigned(static_cast<const ccl::CombineColorNode*>(node)->get_color_type());
 if(type==d::material::AmbientOcclusion){const auto *ao=static_cast<const ccl::AmbientOcclusionNode*>(node);
  return socket==4?unsigned(ao->get_samples()):((socket==5?ao->get_inside():ao->get_only_local())?1u:0u);}
 if(type==d::material::Bevel)return unsigned(static_cast<const ccl::BevelNode*>(node)->get_samples());
 if(type==d::material::GlossyBsdf)return EnumIndex(kGlossyDistributions,static_cast<const ccl::GlossyBsdfNode*>(node)->get_distribution());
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
