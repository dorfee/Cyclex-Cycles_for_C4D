// SPDX-License-Identifier: GPL-3.0-or-later
// Native pinned Cycles Hair, as Blender curves sync; no tessellator/SVM fork.
struct CurveHandle { ccl::Hair* hair=nullptr;ccl::Object* object=nullptr; };
std::map<d::U64,CurveHandle> curves;
d::U64 curveUploads=0;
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
  h.hair->tag_curve_first_key_modified();h.hair->tag_curve_shader_modified();
  h.hair->tag_update(&scene,true);++curveUploads;
 }
 const d::U64 material=d::R64(Data(model,d::Curves,id,f::Material));
 if(materials.at(material).hasBindings)
  throw std::runtime_error("Curves: Image/UV/Normal binding is not connected; use a solid/procedural curve material. No mesh UV substitution.");
 const auto* clayValue=model.Get(d::Settings,1,1);
 auto* shader=clayValue&&d::R32(clayValue->data())?clay:materials.at(material).shader;
 if(created||h.hair->get_used_shaders().size()!=1||h.hair->get_used_shaders()[0]!=shader) {
  ccl::array<ccl::Node*> shaders;shaders.push_back_slow(shader);shader->tag_used(&scene);
  h.hair->set_used_shaders(shaders);h.hair->tag_update(&scene,false);
 }
 if(created||Changed(previous,model,d::Curves,id,f::Transform)||Changed(previous,model,d::Curves,id,f::Properties)) {
  const auto* props=Data(model,d::Curves,id,f::Properties);
  h.object->set_tfm(Tfm(Data(model,d::Curves,id,f::Transform)));
  h.object->set_visibility(d::R32(props)?RayVisibility(d::R32(props+4)):0);
  h.object->set_use_holdout(d::R32(props+8)!=0);h.object->set_pass_id(int(d::R32(props+12)));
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
  const auto* shader=clayValue&&d::R32(clayValue->data())?clay:materials.at(material).shader;
  if(h.object->get_visibility()!=(d::R32(props)?RayVisibility(d::R32(props+4)):0)||
     h.object->get_use_holdout()!=bool(d::R32(props+8))||h.object->get_pass_id()!=int(d::R32(props+12))||
     h.hair->get_used_shaders().size()!=1||h.hair->get_used_shaders()[0]!=shader){error="Native curve properties/material mismatch";return false;}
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
