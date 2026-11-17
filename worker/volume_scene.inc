// SPDX-License-Identifier: GPL-3.0-or-later
// V2 volume grids, as Blender volume sync: each Cinema grid (NanoVDB from GetNanoVDBCopy) becomes an
// OpenVDB grid for the pinned Cycles VDBImageLoader; attributes are named after the grids, Cycles
// builds the bounding mesh itself. No own sampler, solver or grid format.
struct VolumeHandle { ccl::Volume* volume=nullptr;ccl::Object* object=nullptr;unsigned attributes=0; };
std::map<d::U64,VolumeHandle> volumes;
ccl::Shader* volumeDefault=nullptr;
d::U64 volumeUploads=0;
static constexpr d::U64 kVolumeVariantSlot=~d::U64(0)-1;
// The translated material always wires a Surface root; on a volume's bounding mesh that would render a
// solid box. Volume objects use a per-material clone with only the Volume output (Blender volume objects
// render no surface), kept in the material's variant table like curve bindings.
ccl::Shader* VolumeOnlyShader(ccl::Scene& scene,d::U64 materialId)
{
 auto& material=materials.at(materialId);
 auto& variant=material.variants[{0,kVolumeVariantSlot}];
 variant.live=true;
 if(variant.shader&&variant.generation==material.generation)return variant.shader;
 auto graph=ccl::make_unique<ccl::ShaderGraph>();
 std::map<unsigned,ccl::ShaderNode*> nodes;
 for(const auto& [nodeId,node]:material.nodes)nodes[nodeId]=node->clone(graph.get());
 ConnectMaterial(*graph,material.structure,nodes);
 graph->disconnect(graph->output()->input("Surface"));
 graph->disconnect(graph->output()->input("Displacement"));
 if(!variant.shader){variant.shader=scene.create_node<ccl::Shader>();variant.shader->name=ccl::ustring("CyclexVolumeOnly");}
 variant.shader->set_graph(std::move(graph));variant.shader->tag_update(&scene);
 variant.generation=material.generation;
 return variant.shader;
}
// Clay, or a material without a Volume output, would only shade the bounding mesh. Like a new Blender
// volume object, such grids use a default Principled Volume (density/temperature attributes).
const ccl::Shader* ExpectedVolumeShader(const d::Model& model,d::U64 material) const
{
 const auto* clayValue=model.Get(d::Settings,1,1);
 if(clayValue&&d::R32(clayValue->data()))return volumeDefault;
 const auto& m=materials.at(material);
 if(m.structure.size()<d::material::kHeader)return volumeDefault;
 const unsigned root=d::material::VolumeRoot(m.structure.data());
 if(!root||root==~0u)return volumeDefault;
 const auto variant=m.variants.find({0,kVolumeVariantSlot});
 return variant!=m.variants.end()?variant->second.shader:nullptr;
}
ccl::Shader* VolumeShader(ccl::Scene& scene,const d::Model& model,d::U64 material)
{
 if(!volumeDefault) {
  auto graph=ccl::make_unique<ccl::ShaderGraph>();
  auto* node=graph->create_node<ccl::PrincipledVolumeNode>();
  node->set_density_attribute(ccl::ustring("density"));node->set_temperature_attribute(ccl::ustring("temperature"));
  graph->connect(node->output("Volume"),graph->output()->input("Volume"));
  volumeDefault=scene.create_node<ccl::Shader>();volumeDefault->name=ccl::ustring("CyclexDefaultVolume");
  volumeDefault->set_graph(std::move(graph));volumeDefault->tag_update(&scene);
 }
 if(ExpectedVolumeShader(model,material)==volumeDefault)return volumeDefault;
 return VolumeOnlyShader(scene,material);
}
#if defined(WITH_OPENVDB) && defined(WITH_NANOVDB)
static openvdb::GridBase::Ptr VolumeOpenGrid(const unsigned char* record,std::string& error)
{
 const unsigned bytes=d::R32(record);
 try {
  auto buffer=nanovdb::HostBuffer::create(bytes);
  std::memcpy(buffer.data(),record+d::volumes::kRecord,bytes);
  nanovdb::GridHandle<nanovdb::HostBuffer> handle(std::move(buffer));
  if(handle.gridCount()!=1){error="expected exactly one NanoVDB grid";return nullptr;}
  openvdb::GridBase::Ptr grid=nanovdb::tools::nanoToOpenVDB(handle,0);
  if(!grid)error="unsupported NanoVDB grid type";
  return grid;
 } catch(const std::exception& e){error=std::string("NanoVDB: ")+e.what();return nullptr;}
}
// Grid space -> entity local in metres. Cinema documents GetNanoVDBCopy output as possibly mirrored
// along XY for vectors; the bounds Cinema reports for the grid decide whether to undo a Z mirror.
static void VolumeTransform(openvdb::GridBase& grid,const unsigned char* record,std::string& note)
{
 auto xf=grid.transform().copy();
 const openvdb::CoordBBox index=grid.evalActiveVoxelBoundingBox();
 if(!index.empty()) {
  const openvdb::BBoxd world=xf->indexToWorld(index);
  double c[6];for(unsigned i=0;i<6;++i)c[i]=d::RF(record+64+i*4);
  const openvdb::Vec3d voxel=xf->voxelSize();
  const double extent=std::max({world.extents().x(),world.extents().y(),world.extents().z(),1e-9});
  const double tolerance=2*std::max({voxel.x(),voxel.y(),voxel.z()})+1e-4*extent;
  auto same=[&](double a,double b){return std::abs(a-b)<=tolerance;};
  const bool xy=same(world.min().x(),c[0])&&same(world.min().y(),c[1])&&same(world.max().x(),c[3])&&same(world.max().y(),c[4]);
  const bool plain=xy&&same(world.min().z(),c[2])&&same(world.max().z(),c[5]);
  const bool mirrored=xy&&same(world.min().z(),-c[5])&&same(world.max().z(),-c[2]);
  if(!plain&&mirrored)xf->postScale(openvdb::Vec3d(1,1,-1));
  else if(!plain) {
   std::ostringstream text;text<<"NanoVDB bounds ("<<world.min().x()<<','<<world.min().y()<<','<<world.min().z()<<")-("<<world.max().x()<<','<<world.max().y()<<','<<world.max().z()<<") differ from Cinema bounds ("
    <<c[0]<<','<<c[1]<<','<<c[2]<<")-("<<c[3]<<','<<c[4]<<','<<c[5]<<"); grid used unmirrored";
   note=text.str();
  }
 }
 xf->postScale(0.01); // Cinema units -> metres, as kScale for mesh points.
 openvdb::math::Mat4d m=openvdb::math::Mat4d::identity();
 for(int row=0;row<3;++row) {
  for(int column=0;column<3;++column)m(column,row)=d::RF(record+16+(row*4+column)*4); // OpenVDB row vectors
  m(3,row)=d::RF(record+16+(row*4+3)*4);
 }
 xf->postMult(m);
 xf->postScale(100.0); // entity-local space back in Cinema units (cm); the Cycles Object applies 0.01, so object-space density/step follow Cinema units
 grid.setTransform(xf);
}
void VolumeGrid(ccl::Scene& scene,VolumeHandle& h,openvdb::GridBase::ConstPtr grid,const std::string& name,ccl::AttributeStandard standard,bool vector,float clipping)
{
 ccl::Attribute* attr=standard!=ccl::ATTR_STD_NONE?h.volume->attributes.add(standard,ccl::ustring(name)):
  h.volume->attributes.add(ccl::ustring(name),vector?ccl::TypeVector:ccl::TypeFloat,ccl::ATTR_ELEMENT_VOXEL);
 std::unique_ptr<ccl::ImageLoader> loader=std::make_unique<ccl::VDBImageLoader>(grid,name,clipping);
 ccl::ImageParams params;
 attr->data_voxel_for_write()=scene.image_manager->add_image(std::move(loader),params,false);
 ++h.attributes;
}
#endif
void Volumes(ccl::Scene& scene,const d::Model& model,const d::Model* previous,d::U64 id)
{
 namespace f=d::volumes;
 const bool created=!volumes.count(id);auto& h=volumes[id];
 if(created) {
  h.volume=scene.create_node<ccl::Volume>();h.object=scene.create_node<ccl::Object>();
  h.object->name=ccl::ustring("CyclexVolume:"+std::to_string(id));h.object->set_geometry(h.volume);
 }
 ccl::Shader* shader=VolumeShader(scene,model,d::R64(Data(model,d::Volumes,id,f::Material)));
 if(created||h.volume->get_used_shaders().size()!=1||h.volume->get_used_shaders()[0]!=shader) {
  ccl::array<ccl::Node*> shaders;shaders.push_back_slow(shader);shader->tag_used(&scene);
  h.volume->set_used_shaders(shaders);h.volume->tag_update(&scene,false);
 }
 const auto* settings=Data(model,d::Volumes,id,f::Settings);const float clipping=d::RF(settings+4);
 // Clipping is baked by VDBImageLoader into the NanoVDB copy, so it reloads the grids too.
 if(created||Changed(previous,model,d::Volumes,id,f::Geometry)||Changed(previous,model,d::Volumes,id,f::Settings)) {
#if defined(WITH_OPENVDB) && defined(WITH_NANOVDB)
  openvdb::initialize();
  h.volume->clear(true);h.attributes=0;
  h.volume->set_step_size(d::RF(settings));h.volume->set_object_space(d::R32(settings+8)!=0);
  const auto* p=Data(model,d::Volumes,id,f::Geometry);
  const unsigned count=d::R32(p+4);size_t cursor=f::kHeader;
  openvdb::GridBase::ConstPtr firstScalar;bool density=false;
  for(unsigned g=0;g<count;++g) {
   const auto* r=p+cursor;cursor+=f::kRecord+size_t(d::R32(r));
   const std::string name(reinterpret_cast<const char*>(r+88));
   std::string error;openvdb::GridBase::Ptr grid=VolumeOpenGrid(r,error);
   const bool vector=grid&&grid->isType<openvdb::Vec3fGrid>();
   const bool scalar=grid&&(grid->isType<openvdb::FloatGrid>()||grid->isType<openvdb::DoubleGrid>());
   if(grid&&!(d::R32(r+4)==3?vector:scalar)){error="grid type does not match its channel count";grid.reset();}
   if(!grid){std::cerr<<"Cyclex [X] volume "<<id<<" grid '"<<name<<"': "<<error<<" -> skipped\n";continue;}
   std::string note;VolumeTransform(*grid,r,note);
   if(!note.empty())std::cerr<<"Cyclex [!] volume "<<id<<" grid '"<<name<<"': "<<note<<"\n";
   ccl::AttributeStandard standard=ccl::Attribute::name_standard(name.c_str());
   if(standard<ccl::ATTR_STD_VOLUME_DENSITY||standard>ccl::ATTR_STD_VOLUME_VELOCITY_Z)standard=ccl::ATTR_STD_NONE;
   VolumeGrid(scene,h,grid,name,standard,vector,clipping);
   density=density||standard==ccl::ATTR_STD_VOLUME_DENSITY;
   if(scalar&&!firstScalar)firstScalar=grid;
  }
  // Volume Builder grids carry user names; the first scalar grid also feeds "density" so the
  // default Principled Volume shows it. Documented rule, reported once per upload.
  if(!density&&firstScalar) {
   VolumeGrid(scene,h,firstScalar,"density",ccl::ATTR_STD_VOLUME_DENSITY,false,clipping);
   std::cerr<<"Cyclex [i] volume "<<id<<": no grid named 'density'; the first scalar grid is also used as density\n";
  }
  h.volume->tag_update(&scene,true);++volumeUploads;
#else
  throw std::runtime_error("VolumeDesc grids reached a worker built without OpenVDB/NanoVDB");
#endif
 }
 if(created||Changed(previous,model,d::Volumes,id,f::Transform)||Changed(previous,model,d::Volumes,id,f::Properties)||Changed(previous,model,d::Volumes,id,cinecycles::extra::kGeometryField)||Changed(previous,model,d::Volumes,id,cinecycles::motion::kGeometryField)) {
  const auto* props=Data(model,d::Volumes,id,f::Properties);
  h.object->set_tfm(Tfm(Data(model,d::Volumes,id,f::Transform))*ccl::transform_scale(0.01f,0.01f,0.01f)); // grids are in cm, see VolumeTransform
  { auto motion = MotionTfm(model,d::Volumes,id,cinecycles::motion::kGeometryField,ccl::transform_scale(0.01f,0.01f,0.01f)); h.object->set_motion(motion); }
  h.object->set_visibility(d::R32(props)?RayVisibility(d::R32(props+4)):0);
  h.object->set_use_holdout(d::R32(props+8)!=0);h.object->set_pass_id(int(d::R32(props+12)));
  {const auto* group=model.Get(d::Volumes,id,cinecycles::extra::kGeometryField);h.object->set_lightgroup(ccl::ustring(cinecycles::worker::extra_passes::LightGroupName(group?d::R32(group->data()):0)));}
  h.object->tag_update(&scene);
 }
}
void RetireVolumes(ccl::Scene& scene,const d::Model& model)
{
 for(auto it=volumes.begin();it!=volumes.end();)
  if(!model.Present(d::Volumes,it->first)) {
   scene.delete_node(it->second.object);scene.delete_node(it->second.volume);it=volumes.erase(it);
  } else ++it;
}
bool ValidateVolumes(const ccl::Scene& scene,const d::Model& model,std::string& error) const
{
 size_t count=0;
 for(const auto& [key,value]:model.fields)if(key.kind==d::Volumes&&!key.field&&d::R32(value->data())) {
  ++count;const auto found=volumes.find(key.id);
  if(found==volumes.end()){error="Native volume missing";return false;}
  const auto& h=found->second;const auto* props=Data(model,d::Volumes,key.id,d::volumes::Properties);
  const auto* shader=ExpectedVolumeShader(model,d::R64(Data(model,d::Volumes,key.id,d::volumes::Material)));
  if(std::find(scene.objects.begin(),scene.objects.end(),h.object)==scene.objects.end()||h.object->get_geometry()!=h.volume||
     h.object->get_tfm()!=Tfm(Data(model,d::Volumes,key.id,d::volumes::Transform))*ccl::transform_scale(0.01f,0.01f,0.01f)||
     h.object->get_visibility()!=(d::R32(props)?RayVisibility(d::R32(props+4)):0)||
     h.object->get_use_holdout()!=bool(d::R32(props+8))||h.object->get_pass_id()!=int(d::R32(props+12))||
     h.volume->get_used_shaders().size()!=1||h.volume->get_used_shaders()[0]!=shader||
     h.volume->get_step_size()!=d::RF(Data(model,d::Volumes,key.id,d::volumes::Settings))||
     h.volume->get_object_space()!=(d::R32(Data(model,d::Volumes,key.id,d::volumes::Settings)+8)!=0))
   {error="Native volume binding/transform/properties/shader mismatch";return false;}
 }
 if(count!=volumes.size()){error="Native volume entity count mismatch";return false;}return true;
}
