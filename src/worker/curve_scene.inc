// SPDX-License-Identifier: GPL-3.0-or-later
// Native pinned Cycles Hair, as Blender curves sync; no tessellator/SVM fork.
struct CurveHandle { ccl::Hair* hair=nullptr;ccl::Object* object=nullptr;bool alpha=false; };
ccl::Shader* strandShaders[2]{};
// Strands without an assigned material: Principled Hair (Chiang) in the per-key strand colour. The opacity
// mix exists only in the second variant, so opaque hair pays no transparent-shadow cost.
ccl::Shader* StrandShader(ccl::Scene& scene,bool alpha)
{
 auto*& shader=strandShaders[alpha?1:0];
 if(shader)return shader;
 auto graph=ccl::make_unique<ccl::ShaderGraph>();
 auto* colour=graph->create_node<ccl::AttributeNode>();colour->set_attribute(ccl::ustring("cyclex_hair_color"));
 auto* hair=graph->create_node<ccl::PrincipledHairBsdfNode>();
 hair->set_model(ccl::NODE_PRINCIPLED_HAIR_CHIANG);hair->set_parametrization(ccl::NODE_PRINCIPLED_HAIR_REFLECTANCE);
 graph->connect(colour->output("Color"),hair->input("Color"));
 if(alpha) {
  auto* clear=graph->create_node<ccl::TransparentBsdfNode>();clear->set_color(ccl::make_float3(1,1,1));
  auto* mix=graph->create_node<ccl::MixClosureNode>();
  graph->connect(colour->output("Alpha"),mix->input("Fac"));
  graph->connect(clear->output("BSDF"),mix->input("Closure1"));graph->connect(hair->output("BSDF"),mix->input("Closure2"));
  graph->connect(mix->output("Closure"),graph->output()->input("Surface"));
 } else graph->connect(hair->output("BSDF"),graph->output()->input("Surface"));
 shader=scene.create_node<ccl::Shader>();shader->set_graph(std::move(graph));shader->tag_update(&scene);
 return shader;
}
static constexpr d::U64 kDefaultMaterial=1; // plugin MaterialId(nullptr)
std::map<d::U64,CurveHandle> curves;
d::U64 curveUploads=0;
static constexpr d::U64 kCurveVariantSlot=~d::U64(0);
// Per-curve clone of a material that owns image/UV coordinate nodes. Curves have one UV
// (root UV, no tag projection) and no tangent frame, so tangent-space Normal Maps degrade
// to the geometric normal (same rule as projected meshes) and a missing UV is magenta.
ccl::Shader* CurveBindingShader(ccl::Scene& scene,d::U64 materialId,d::U64 curveId,bool hasUv)
{
 auto& material=materials.at(materialId);
 auto& variant=material.variants[{curveId,kCurveVariantSlot}];
 variant.live=true;
 const d::U64 layout=hasUv?1:0;
 if(variant.shader&&variant.generation==material.generation&&variant.uvLayout==layout)return variant.shader;
 auto graph=ccl::make_unique<ccl::ShaderGraph>();
 std::map<unsigned,ccl::ShaderNode*> nodes;
 for(const auto& [nodeId,node]:material.nodes)nodes[nodeId]=node->clone(graph.get());
 ConnectMaterial(*graph,material.structure,nodes);
 bool missing=false;
 for(const auto& [nodeId,node]:nodes) {
  const unsigned type=d::material::TypeOf(material.structure.data(),nodeId);
  if(type==d::material::UvMap){if(!hasUv){missing=true;continue;}static_cast<ccl::AttributeNode*>(node)->set_attribute(UvName(0));}
  else if(type==d::material::ImageTexture&&!node->input("Vector")->link) {
   if(!hasUv){missing=true;continue;}
   auto* attribute=graph->create_node<ccl::AttributeNode>();attribute->set_attribute(UvName(0));
   graph->connect(attribute->output("Vector"),node->input("Vector"));
  } else if(type==d::material::NormalMap&&static_cast<ccl::NormalMapNode*>(node)->get_space()==ccl::NODE_NORMAL_MAP_TANGENT) {
   auto* geometry=graph->create_node<ccl::GeometryNode>();
   const auto links=node->output("Normal")->links;
   for(auto* input:links){graph->disconnect(input);graph->connect(geometry->output("Normal"),input);}
  }
 }
 if(missing) {
  graph=ccl::make_unique<ccl::ShaderGraph>();
  auto* magenta=graph->create_node<ccl::DiffuseBsdfNode>();magenta->set_color(ccl::make_float3(1,0,1));
  graph->connect(magenta->output("BSDF"),graph->output()->input("Surface"));
  std::cerr<<"Cyclex [X] curves "<<curveId<<": material "<<materialId<<" needs UV but the curve has none (enable Root UV in the Object Tag) -> magenta placeholder\n";
 }
 if(!variant.shader)variant.shader=scene.create_node<ccl::Shader>();
 variant.shader->set_graph(std::move(graph));variant.shader->set_displacement_method(MaterialDisplacementMethod(material));variant.shader->tag_update(&scene);
 variant.generation=material.generation;variant.uvLayout=layout;
 return variant.shader;
}
void Curves(ccl::Scene& scene,const d::Model& model,const d::Model* previous,d::U64 id)
{
 namespace f=d::curves;
 const auto* p=Data(model,d::Curves,id,f::Geometry);
 const unsigned count=d::R32(p+4),keys=d::R32(p+8),shape=d::R32(p+12);
 const bool created=!curves.count(id);auto& h=curves[id];
 if(created) {
  h.hair=scene.create_node<ccl::Hair>();h.object=scene.create_node<ccl::Object>();
  h.object->name=ccl::ustring("CyclexCurves:"+std::to_string(id));h.object->set_geometry(h.hair);
 }
 const bool geometry=created||Changed(previous,model,d::Curves,id,f::Geometry);
 if(geometry) {
  h.hair->resize_curves(int(count),int(keys));
  h.hair->curve_shape=static_cast<ccl::CurveShapeType>(shape);
  auto* positions=h.hair->attributes.find(ccl::ATTR_STD_POSITION);
  auto* radius=h.hair->attributes.find(ccl::ATTR_STD_RADIUS);
  auto* xyz=positions->data_for_write<ccl::packed_float3>();auto* r=radius->data_for_write<float>();
  for(unsigned c=0;c<count;++c){h.hair->get_curve_first_key()[c]=int(d::R32(p+f::kHeader+c*4));h.hair->get_curve_shader()[c]=0;}
  const auto* values=p+f::kHeader+count*4;
  for(unsigned k=0;k<keys;++k){xyz[k]=Vec(values+k*16);r[k]=d::RF(values+k*16+12);}
  positions->modified=true;radius->modified=true;
  // Cycles does not derive these; Blender's curve sync supplies them (Hair Info node and
  // Principled Hair "Random" read them). Intercept: normalised arc length per key, Length:
  // total arc length per curve, Random: per-curve hash in [0,1).
  auto* intercept=h.hair->attributes.add(ccl::ATTR_STD_CURVE_INTERCEPT);
  auto* length=h.hair->attributes.add(ccl::ATTR_STD_CURVE_LENGTH);
  auto* random=h.hair->attributes.add(ccl::ATTR_STD_CURVE_RANDOM);
  const unsigned attrs=d::R32(p+16);
  ccl::Attribute* uvStd=nullptr,*uvNamed=nullptr,*colour=nullptr;
  if(attrs&f::kAttrUv){uvStd=h.hair->attributes.add(ccl::ATTR_STD_UV);uvNamed=h.hair->attributes.add(UvName(0),ccl::TypeFloat2,ccl::ATTR_ELEMENT_CURVE);}
  else{h.hair->attributes.remove(ccl::ATTR_STD_UV);h.hair->attributes.remove(UvName(0));}
  if(attrs&f::kAttrColor)colour=h.hair->attributes.add(ccl::ustring("cyclex_hair_color"),ccl::TypeRGBA,ccl::ATTR_ELEMENT_CURVE_KEY);
  else h.hair->attributes.remove(ccl::ustring("cyclex_hair_color"));
  h.hair->attributes.resize();
  auto* iw=intercept->data_for_write<float>();auto* lw=length->data_for_write<float>();auto* rw=random->data_for_write<float>();
  for(unsigned c=0;c<count;++c) {
   const unsigned first=d::R32(p+f::kHeader+c*4),end=c+1<count?d::R32(p+f::kHeader+c*4+4):keys;
   float total=0;iw[first]=0;
   for(unsigned k=first+1;k<end;++k){total+=ccl::len(ccl::float3(xyz[k])-ccl::float3(xyz[k-1]));iw[k]=total;}
   for(unsigned k=first;k<end;++k)iw[k]=total>0?iw[k]/total:0.f;
   lw[c]=total;rw[c]=ccl::hash_uint2_to_float(c,0);
  }
  const auto* extra=values+size_t(keys)*16;
  if(uvStd){
   auto* a=uvStd->data_for_write<ccl::float2>();auto* b=uvNamed->data_for_write<ccl::float2>();
   for(unsigned c=0;c<count;++c){a[c]=b[c]=ccl::make_float2(d::RF(extra+c*8),d::RF(extra+c*8+4));}
   uvStd->modified=uvNamed->modified=true;extra+=size_t(count)*8;
  }
  if(colour){
   auto* a=colour->data_for_write<ccl::float4>();
   h.alpha=false;
   for(unsigned k=0;k<keys&&!h.alpha;++k)h.alpha=d::RF(extra+k*16+12)<1.f;
   for(unsigned k=0;k<keys;++k)a[k]=ccl::make_float4(d::RF(extra+k*16),d::RF(extra+k*16+4),d::RF(extra+k*16+8),d::RF(extra+k*16+12));
   colour->modified=true;
  }
  intercept->modified=length->modified=random->modified=true;
  h.hair->tag_curve_first_key_modified();h.hair->tag_curve_shader_modified();
  h.hair->tag_update(&scene,true);++curveUploads;
 }
 const d::U64 material=d::R64(Data(model,d::Curves,id,f::Material));
 const auto* clayValue=model.Get(d::Settings,1,1);
 // Image/UV materials get a per-curve variant: UvMap / unlinked Image Texture read the root UV
 // attribute. No tag projection exists for curves; missing UV is diagnosed, never substituted.
 auto* shader=clayValue&&d::R32(clayValue->data())?clay:
  material==kDefaultMaterial&&(d::R32(p+16)&f::kAttrColor)?StrandShader(scene,h.alpha):
  (materials.at(material).hasBindings?CurveBindingShader(scene,material,id,(d::R32(p+16)&f::kAttrUv)!=0):materials.at(material).shader);
 if(created||h.hair->get_used_shaders().size()!=1||h.hair->get_used_shaders()[0]!=shader) {
  ccl::array<ccl::Node*> shaders;shaders.push_back_slow(shader);shader->tag_used(&scene);
  h.hair->set_used_shaders(shaders);h.hair->tag_update(&scene,false);
 }
 if(created||Changed(previous,model,d::Curves,id,f::Transform)||Changed(previous,model,d::Curves,id,f::Properties)||Changed(previous,model,d::Curves,id,cinecycles::extra::kGeometryField)||Changed(previous,model,d::Curves,id,cinecycles::motion::kGeometryField)) {
  const auto* props=Data(model,d::Curves,id,f::Properties);
  h.object->set_tfm(Tfm(Data(model,d::Curves,id,f::Transform)));
  { auto motion = MotionTfm(model,d::Curves,id,cinecycles::motion::kGeometryField); h.object->set_motion(motion); }
  h.object->set_visibility(d::R32(props)?RayVisibility(d::R32(props+4)):0);
  h.object->set_use_holdout(d::R32(props+8)!=0);h.object->set_pass_id(int(d::R32(props+12)));
  {const auto* group=model.Get(d::Curves,id,cinecycles::extra::kGeometryField);h.object->set_lightgroup(ccl::ustring(cinecycles::worker::extra_passes::LightGroupName(group?d::R32(group->data()):0)));}
  h.object->tag_update(&scene);
 }
}
void RetireCurves(ccl::Scene& scene,const d::Model& model)
{
 for(auto it=curves.begin();it!=curves.end();)
  if(!model.Present(d::Curves,it->first)) {
   scene.delete_node(it->second.object);scene.delete_node(it->second.hair);it=curves.erase(it);
  } else ++it;
}
bool ValidateCurves(const ccl::Scene& scene,const d::Model& model,std::string& error) const
{
 size_t count=0;
 for(const auto& [key,value]:model.fields)if(key.kind==d::Curves&&!key.field&&d::R32(value->data())) {
  ++count;const auto found=curves.find(key.id);
  if(found==curves.end()){error="Native curve missing";return false;}
  const auto* p=Data(model,d::Curves,key.id,d::curves::Geometry);const auto& h=found->second;
  if(std::find(scene.objects.begin(),scene.objects.end(),h.object)==scene.objects.end()||h.object->get_geometry()!=h.hair||h.object->get_tfm()!=Tfm(Data(model,d::Curves,key.id,d::curves::Transform))||
     h.hair->num_keys()!=d::R32(p+8)||h.hair->get_curve_first_key().size()!=d::R32(p+4)||unsigned(h.hair->curve_shape)!=d::R32(p+12)) {
   error="Native curve binding/topology/transform mismatch";return false;
  }
  const auto* props=Data(model,d::Curves,key.id,d::curves::Properties);
  const d::U64 material=d::R64(Data(model,d::Curves,key.id,d::curves::Material));
  const auto* clayValue=model.Get(d::Settings,1,1);
  const auto& mat=materials.at(material);const auto variant=mat.variants.find({key.id,kCurveVariantSlot});
  const auto* shader=clayValue&&d::R32(clayValue->data())?clay:material==kDefaultMaterial&&(d::R32(p+16)&d::curves::kAttrColor)?strandShaders[h.alpha?1:0]:(mat.hasBindings&&variant!=mat.variants.end()?variant->second.shader:mat.shader);
  if(h.object->get_visibility()!=(d::R32(props)?RayVisibility(d::R32(props+4)):0)||
     h.object->get_use_holdout()!=bool(d::R32(props+8))||h.object->get_pass_id()!=int(d::R32(props+12))||
     h.hair->get_used_shaders().size()!=1||h.hair->get_used_shaders()[0]!=shader){error="Native curve properties/material mismatch";return false;}
  if(h.hair->attributes.find(ccl::ATTR_STD_CURVE_INTERCEPT)==nullptr||h.hair->attributes.find(ccl::ATTR_STD_CURVE_LENGTH)==nullptr||h.hair->attributes.find(ccl::ATTR_STD_CURVE_RANDOM)==nullptr||(h.hair->attributes.find(ccl::ATTR_STD_UV)!=nullptr)!=((d::R32(p+16)&d::curves::kAttrUv)!=0)){error="Native curve per-strand attributes mismatch";return false;}
  for(unsigned c=0;c<d::R32(p+4);++c)if(h.hair->get_curve_first_key()[c]!=int(d::R32(p+d::curves::kHeader+c*4))||h.hair->get_curve_shader()[c])
      {error="Native curve segment/shader mismatch";return false;}
  const auto* xyz=h.hair->attributes.find(ccl::ATTR_STD_POSITION)->data<ccl::packed_float3>();
  const auto* radius=h.hair->attributes.find(ccl::ATTR_STD_RADIUS)->data<float>();
  const auto* values=p+d::curves::kHeader+d::R32(p+4)*4;
  for(unsigned k=0;k<d::R32(p+8);++k)if(xyz[k].x!=d::RF(values+k*16)||xyz[k].y!=d::RF(values+k*16+4)||
    xyz[k].z!=d::RF(values+k*16+8)||radius[k]!=d::RF(values+k*16+12)){error="Native curve keys/radius mismatch";return false;}
 }
 if(count!=curves.size()){error="Native curve entity count mismatch";return false;}return true;
}
