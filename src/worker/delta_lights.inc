// SPDX-License-Identifier: GPL-3.0-or-later
// Adapter for ready Cycles Point/Spot/Area/Sun/Background and shader nodes.
// Included inside DeltaScene. Session cancellation/drain remains at the existing caller.
static unsigned LightWord(const d::Model& m,d::U64 id,unsigned offset,unsigned fallback)
{const auto *v=m.Get(d::Light,id,d::lighting::kField);return v?d::R32(v->data()+offset):fallback;}
static float LightFloat(const d::Model& m,d::U64 id,unsigned offset,float fallback)
{const auto *v=m.Get(d::Light,id,d::lighting::kField);return v?d::RF(v->data()+offset):fallback;}
static std::string LightPath(const d::Model& m,d::U64 id,unsigned field)
{const auto *v=m.Get(d::Light,id,field);return v?std::string(reinterpret_cast<const char*>(v->data())):std::string();}
// A Dome whose strength is zero (disabled object or Override OFF) emits nothing: no World
// shader, Sky Texture or 1024 MIS importance map is built for it.
static bool DarkDome(const d::Model& m,d::U64 id)
{const auto *v=m.Get(d::Light,id,2);return v && v->size()>=12 && d::RF(v->data())==0 && d::RF(v->data()+4)==0 && d::RF(v->data()+8)==0;}
static ccl::ustring LightColorspace(const d::Model& m,d::U64 id)
{const unsigned c=LightWord(m,id,16,0);return c==1?ccl::u_colorspace_scene_linear_srgb:c==2?ccl::u_colorspace_scene_linear:ccl::u_colorspace_auto;}
static ccl::Transform LightTransform(const d::Model& model,d::U64 id,unsigned type)
{
 const auto p=Vec(Data(model,d::Light,id,1));
 if(type==d::lighting::Point && LightPath(model,id,d::lighting::kImage).empty() && LightPath(model,id,d::lighting::kIes).empty())return ccl::transform_translate(p);
 const auto u=Vec(Data(model,d::Light,id,5)),v=Vec(Data(model,d::Light,id,6)),n=Vec(Data(model,d::Light,id,7));
 return ccl::make_transform(u.x,v.x,-n.x,p.x,u.y,v.y,-n.y,p.y,u.z,v.z,-n.z,p.z);
}
static bool IesText(const std::string& path,std::string& text)
{
 FILE *file=ccl::path_fopen(path,"rb");if(!file)return false;
 std::vector<char> bytes(4*1024*1024+1);
 const size_t count=std::fread(bytes.data(),1,bytes.size(),file);const bool failed=std::ferror(file)!=0;std::fclose(file);
 if(failed || !count || count==bytes.size())return false;
 text.assign(bytes.data(),count);ccl::IESFile check;return check.load(text);
}
template<class ImageNode> void LightImage(ccl::Scene& scene,ImageNode *node,d::U64 id)
{
 if(diagnostic)
 {
  const auto report=diagnostic;
  auto loader=ccl::make_unique<DiagnosticImageLoader>(node->get_filename().string(),
      [report,id](unsigned state,const std::string& text){report(cinecycles::diagnostic::Light,state,id,0,0,d::lighting::kImage,0,0,"Light image: "+text);});
  node->handle=scene.image_manager->add_image(std::move(loader),node->image_params(),false);
 }
 else node->handle=scene.image_manager->add_image(node->get_filename().string(),node->image_params());
}
ccl::unique_ptr<ccl::ShaderGraph> LampGraph(ccl::Scene& scene,const d::Model& model,d::U64 id,LampHandle *retained)
{
 auto graph=ccl::make_unique<ccl::ShaderGraph>();
 auto *emission=graph->create_node<ccl::EmissionNode>();
 emission->set_color(ccl::make_float3(1,1,1));emission->set_strength(1);
 const std::string image=LightPath(model,id,d::lighting::kImage),ies=LightPath(model,id,d::lighting::kIes);
 ccl::ShaderOutput *strength=nullptr; // IES distribution, when present
 if(!image.empty() && (retained?ccl::path_is_file(image):lights.at(id).image!=nullptr))
 {
  auto *texture=graph->create_node<ccl::ImageTextureNode>();
  texture->set_filename(ccl::ustring(image));texture->set_colorspace(LightColorspace(model,id));
  if(retained)LightImage(scene,texture,id);else texture->handle=lights.at(id).image->handle;
  auto *uv=graph->create_node<ccl::TextureCoordinateNode>();
  graph->connect(uv->output("UV"),texture->input("Vector"));
  graph->connect(texture->output("Color"),emission->input("Color"));
  if(retained)retained->image=texture;
 }
 else if(!image.empty() && retained)Observe(cinecycles::diagnostic::Light,cinecycles::diagnostic::Warning,id,0,0,d::lighting::kImage,0,0,"Light texture unavailable on worker; uniform color retained: "+image);
 if(!ies.empty())
 {
  std::string text;
  const bool valid=retained?IesText(ies,text):lights.at(id).ies!=nullptr;
  if(!retained && valid)text=lights.at(id).ies->get_ies().string();
  if(valid)
  {
   auto *profile=graph->create_node<ccl::IESLightNode>();profile->set_filename(ccl::ustring(ies));profile->set_ies(ccl::ustring(text));
   profile->set_strength(LightFloat(model,id,32,1));
   strength=profile->output("Fac");
   if(retained)retained->ies=profile;
  }
  else
  {
   emission->set_strength(0); // A missing photometric distribution must not become a point light.
   if(retained)Observe(cinecycles::diagnostic::Light,cinecycles::diagnostic::Warning,id,0,0,d::lighting::kIes,0,0,"IES profile missing, invalid or above 4 MiB; emitter disabled: "+ies);
  }
 }
 // Non-physical distance falloff (Cinema light Falloff as Redshift renders it): Cycles Light
 // Falloff "Constant" cancels 1/d^2; Linear also scales by clamp(1 - d/radius). Suns and
 // Domes never reach here with a falloff (ray length is infinite for them).
 const unsigned falloff=LightWord(model,id,36,d::lighting::Physical);
 const unsigned type=d::R32(Data(model,d::Light,id,4));
 if(falloff!=d::lighting::Physical && type!=d::lighting::Sun && type!=d::lighting::Dome)
 {
  auto *fall=graph->create_node<ccl::LightFalloffNode>();fall->set_strength(1);fall->set_smooth(0);
  if(strength)graph->connect(strength,fall->input("Strength"));
  strength=fall->output("Constant");
  if(falloff==d::lighting::Linear)
  {
   auto *path=graph->create_node<ccl::LightPathNode>();
   auto *ratio=graph->create_node<ccl::MathNode>();ratio->set_math_type(ccl::NODE_MATH_DIVIDE);
   ratio->set_value2(std::max(LightFloat(model,id,40,1),1e-6f));
   graph->connect(path->output("Ray Length"),ratio->input("Value1"));
   auto *rest=graph->create_node<ccl::MathNode>();rest->set_math_type(ccl::NODE_MATH_SUBTRACT);
   rest->set_value1(1);rest->set_use_clamp(true);
   graph->connect(ratio->output("Value"),rest->input("Value2"));
   auto *product=graph->create_node<ccl::MathNode>();product->set_math_type(ccl::NODE_MATH_MULTIPLY);
   graph->connect(strength,product->input("Value1"));graph->connect(rest->output("Value"),product->input("Value2"));
   strength=product->output("Value");
  }
 }
 if(strength && emission->get_strength()>0)graph->connect(strength,emission->input("Strength"));
 graph->connect(emission->output("Emission"),graph->output()->input("Surface"));
 return graph;
}
// A Cycles portal is sampled through the World background light. Without a lit Dome there is
// none, and the GPU kernel then reads a missing light while shading the background (illegal
// address). A disabled portal guides nothing either. Such a portal is kept as a dark light.
// World() runs before Light(), so worldLight already reflects this model.
bool PortalFlag(const d::Model& model,d::U64 id) const
{const unsigned type=d::R32(Data(model,d::Light,id,4));return (type==d::lighting::Rectangle||type==d::lighting::Ellipse)&&(LightWord(model,id,4,0)&d::lighting::Portal);}
bool PortalActive(const d::Model& model,d::U64 id) const
{return PortalFlag(model,id) && worldLight && !DarkDome(model,id);}
void Light(ccl::Scene& scene,const d::Model& model,const d::Model *previous,d::U64 id)
{
 const unsigned type=d::R32(Data(model,d::Light,id,4));if(type==d::lighting::Dome)return;
 const bool portal=PortalActive(model,id),inactivePortal=!portal && PortalFlag(model,id);
 auto& h=lights[id];bool changed=!h.light || h.portal!=portal || (h.glow && h.glowWorld!=worldHash);
 for(unsigned f=1;f<=d::lighting::kIes;++f)changed=changed||Changed(previous,model,d::Light,id,f);
 changed=changed||Changed(previous,model,d::Light,id,cinecycles::extra::kLightField);
 changed=changed||Changed(previous,model,d::Light,id,d::kLinkLightField);
 if(!changed)return;
 if(!h.light || h.type!=type)
 {
  auto *old=h.light;
  if(type==d::lighting::Spot)h.light=scene.create_node<ccl::SpotLight>();
  else if(type==d::lighting::Sun)h.light=scene.create_node<ccl::SunLight>();
  else if(type==d::lighting::Rectangle || type==d::lighting::Ellipse)h.light=scene.create_node<ccl::AreaLight>();
  else h.light=scene.create_node<ccl::PointLight>();
  if(!h.object){h.object=scene.create_node<ccl::Object>();h.object->name=ccl::ustring("CinecyclesLight:"+std::to_string(id));}
  h.object->set_geometry(h.light);h.type=type;if(old)scene.delete_node(old);
 }
 {
  const auto *group=model.Get(d::Light,id,cinecycles::extra::kLightField);
  h.object->set_lightgroup(ccl::ustring(cinecycles::worker::extra_passes::LightGroupName(group?d::R32(group->data()):0)));
 }
 {
  // Light linking (Project tab): which receiver/blocker sets this light reaches; all ones = every object.
  const auto *link=model.Get(d::Light,id,d::kLinkLightField);
  h.object->set_light_set_membership(link?d::R64(link->data()):~uint64_t(0));
  h.object->set_shadow_set_membership(link?d::R64(link->data()+8):~uint64_t(0));
 }
 if(!h.shader || Changed(previous,model,d::Light,id,d::lighting::kField) ||
     Changed(previous,model,d::Light,id,d::lighting::kImage) || Changed(previous,model,d::Light,id,d::lighting::kIes))
 {
  if(!h.shader)h.shader=scene.create_node<ccl::Shader>();h.image=nullptr;h.ies=nullptr;
  h.editable=LampGraph(scene,model,id,&h);h.shader->set_graph(LampGraph(scene,model,id,nullptr));h.shader->tag_update(&scene);
 }
 ccl::array<ccl::Node*> shaders;shaders.push_back_slow(h.shader);h.light->set_used_shaders(shaders);
 h.light->set_strength(inactivePortal?ccl::zero_float3():Vec(Data(model,d::Light,id,2)));h.portal=portal;
 if(inactivePortal && !DarkDome(model,id))
  Observe(cinecycles::diagnostic::Light,cinecycles::diagnostic::Warning,id,0,0,d::lighting::kField,0,0,"Portal ignored: the scene has no lit Dome to guide.");
 const unsigned flags=LightWord(model,id,4,d::lighting::CastShadow|d::lighting::Mis|d::lighting::Normalize);
 h.light->set_cast_shadow((flags&d::lighting::CastShadow)!=0);h.light->set_use_mis((flags&d::lighting::Mis)!=0);
 h.light->set_use_caustics((flags&d::lighting::Caustics)!=0);h.light->set_normalize((flags&d::lighting::Normalize)!=0);
 h.light->set_max_bounces(int(LightWord(model,id,8,1024)));
 if(type==d::lighting::Rectangle || type==d::lighting::Ellipse)
 {
  auto *area=static_cast<ccl::AreaLight*>(h.light);
  area->set_sizeu(d::RF(Data(model,d::Light,id,8)));area->set_sizev(d::RF(Data(model,d::Light,id,9)));
  area->set_spread(d::RF(Data(model,d::Light,id,10)));area->set_ellipse(type==d::lighting::Ellipse);
  area->set_is_portal(portal);
 }
 else if(type==d::lighting::Sun)static_cast<ccl::SunLight*>(h.light)->set_angle(LightFloat(model,id,28,0.00918043f));
 else
 {
  static_cast<ccl::PointLight*>(h.light)->set_radius(d::RF(Data(model,d::Light,id,3)));
  if(type==d::lighting::Spot)
  {auto *spot=static_cast<ccl::SpotLight*>(h.light);spot->set_angle(LightFloat(model,id,20,0.785398163f));spot->set_smooth(LightFloat(model,id,24,0));}
 }
 h.object->set_tfm(LightTransform(model,id,type));
 h.object->set_visibility(d::R32(Data(model,d::Light,id,11))?ccl::PATH_RAY_VISIBILITY_OBJECT_ALL:ccl::PATH_RAY_VISIBILITY_OBJECT_ALL&~ccl::PATH_RAY_VISIBILITY_CAMERA);
 h.light->tag_update(&scene);h.object->tag_update(&scene);++lightUpdates;
 PortalGlow(scene,model,id,h,portal && (flags&d::lighting::PortalEmits));
}
// Portal that adds light: a second, ordinary area light in the window emits the World seen
// through it times the portal strength. Rays pass through Cycles lights, so the World behind
// still counts once: Multiplier 1 doubles the light through the window. An un-normalized
// Cycles area light has radiance strength/pi, hence the factor pi. Hidden from camera rays:
// the window itself keeps showing the World.
void DropGlow(ccl::Scene& scene,LampHandle& h)
{if(h.glowObject)scene.delete_node(h.glowObject);if(h.glow)scene.delete_node(static_cast<ccl::Light*>(h.glow));if(h.glowShader)scene.delete_node(h.glowShader);h.glowObject=nullptr;h.glow=nullptr;h.glowShader=nullptr;h.glowWorld=0;}
void PortalGlow(ccl::Scene& scene,const d::Model& model,d::U64 id,LampHandle& h,bool wanted)
{
 if(!wanted){if(h.glow){DropGlow(scene,h);++lightUpdates;}return;}
 auto *area=static_cast<ccl::AreaLight*>(h.light);
 if(!h.glow)
 {
  h.glow=scene.create_node<ccl::AreaLight>();h.glowObject=scene.create_node<ccl::Object>();h.glowShader=scene.create_node<ccl::Shader>();
  h.glowObject->name=ccl::ustring("CinecyclesPortalLight:"+std::to_string(id));h.glowObject->set_geometry(h.glow);
  ccl::array<ccl::Node*> shaders;shaders.push_back_slow(h.glowShader);h.glow->set_used_shaders(shaders);
 }
 if(h.glowWorld!=worldHash){h.glowShader->set_graph(WorldGraph(scene,model,nullptr,true));h.glowShader->tag_update(&scene);h.glowWorld=worldHash;}
 h.glow->set_strength(Vec(Data(model,d::Light,id,2))*3.14159265f);h.glow->set_normalize(false);
 h.glow->set_cast_shadow(area->get_cast_shadow());h.glow->set_use_mis(area->get_use_mis());h.glow->set_use_caustics(area->get_use_caustics());
 h.glow->set_max_bounces(area->get_max_bounces());
 h.glow->set_sizeu(area->get_sizeu());h.glow->set_sizev(area->get_sizev());h.glow->set_spread(area->get_spread());h.glow->set_ellipse(area->get_ellipse());
 h.glowObject->set_tfm(h.object->get_tfm());h.glowObject->set_lightgroup(h.object->get_lightgroup());
 h.glowObject->set_light_set_membership(h.object->get_light_set_membership());h.glowObject->set_shadow_set_membership(h.object->get_shadow_set_membership());
 h.glowObject->set_visibility(ccl::PATH_RAY_VISIBILITY_OBJECT_ALL&~ccl::PATH_RAY_VISIBILITY_CAMERA);
 h.glow->tag_update(&scene);h.glowObject->tag_update(&scene);++lightUpdates;
}
// emitter: the same Dome lookup as an Emission closure for a light shader. A light shader has
// no background ray; its Incoming points back along the ray, so the lookup uses -Incoming
// (negated basis vectors) and gives exactly the World seen in that direction.
ccl::unique_ptr<ccl::ShaderGraph> WorldGraph(ccl::Scene& scene,const d::Model& model,std::map<d::U64,DomeNodes> *retained,bool emitter=false)
{
 auto graph=ccl::make_unique<ccl::ShaderGraph>();ccl::ShaderOutput *combined=nullptr;
 auto direction=[&]()->ccl::ShaderOutput*{if(emitter)return graph->create_node<ccl::GeometryNode>()->output("Incoming");return graph->create_node<ccl::TextureCoordinateNode>()->output("Generated");};
 const float side=emitter?-1.0f:1.0f;
 for(const auto& [key,value]:model.fields)
 {
  if(key.kind!=d::Light || key.field || !d::R32(value->data()) || d::R32(Data(model,d::Light,key.id,4))!=d::lighting::Dome || DarkDome(model,key.id))continue;
  const auto id=key.id;DomeNodes nodes;
  ccl::ShaderNode *background=nullptr;
  if(emitter){auto *emission=graph->create_node<ccl::EmissionNode>();emission->set_strength(1);background=emission;}
  else{auto *world=graph->create_node<ccl::BackgroundNode>();world->set_strength(1);nodes.background=world;background=world;}
  nodes.tint=graph->create_node<ccl::VectorMathNode>();nodes.tint->set_math_type(ccl::NODE_VECTOR_MATH_MULTIPLY);
  nodes.tint->set_vector1(ccl::make_float3(1,1,1));nodes.tint->set_vector2(Vec(Data(model,d::Light,id,2)));
  const std::string path=LightPath(model,id,d::lighting::kImage);
  const auto *skyField=model.Get(d::Light,id,d::lighting::kSky);
  if(skyField && (d::R32(skyField->data()+8)&d::lighting::Enabled))
  {
   // RS Sun & Sky -> Cycles Sky Texture. Source space is Y-up; the sky is Z-up. Use the
   // unrotated Dome axis mapping (X=x, Y=-z, Z=y) for both the lookup and the sun.
   const unsigned char *s=skyField->data();
   auto *sky=graph->create_node<ccl::SkyTextureNode>();nodes.sky=sky;
   const unsigned skyModel=d::R32(s+4);
   sky->set_sky_type(skyModel==d::lighting::Hosek?ccl::NODE_SKY_HOSEK:skyModel==d::lighting::Preetham?ccl::NODE_SKY_PREETHAM:ccl::NODE_SKY_MULTIPLE_SCATTERING);
   const ccl::float3 sun=ccl::normalize(ccl::make_float3(d::RF(s+32),-d::RF(s+40),d::RF(s+36)));
   sky->set_sun_direction(sun);
   // Kernel: sun = spherical(elevation-pi/2, rotation-pi/2) -> rotation = atan2(-x, y).
   sky->set_sun_elevation(std::asin(std::clamp(sun.z,-1.0f,1.0f)));sky->set_sun_rotation(std::atan2(-sun.x,sun.y));
   sky->set_turbidity(d::RF(s+12));sky->set_ground_albedo(d::RF(s+16));sky->set_ozone_density(d::RF(s+20));
   sky->set_sun_disc((d::R32(s+8)&d::lighting::SunDisc)!=0);sky->set_sun_size(d::RF(s+24));sky->set_sun_intensity(d::RF(s+28));
   auto *coordinates=direction();auto *combine=graph->create_node<ccl::CombineXYZNode>();
   const ccl::float3 basis[3]={ccl::make_float3(side,0,0),ccl::make_float3(0,0,-side),ccl::make_float3(0,side,0)};const char *axis[3]={"X","Y","Z"};
   for(unsigned i=0;i<3;++i)
   {
    nodes.basis[i]=graph->create_node<ccl::VectorMathNode>();nodes.basis[i]->set_math_type(ccl::NODE_VECTOR_MATH_DOT_PRODUCT);
    nodes.basis[i]->set_vector2(basis[i]);graph->connect(coordinates,nodes.basis[i]->input("Vector1"));
    graph->connect(nodes.basis[i]->output("Value"),combine->input(axis[i]));
   }
   graph->connect(combine->output("Vector"),sky->input("Vector"));graph->connect(sky->output("Color"),nodes.tint->input("Vector1"));
  }
  else if(!path.empty() && (retained?ccl::path_is_file(path):domes.at(id).image!=nullptr))
  {
   nodes.image=graph->create_node<ccl::EnvironmentTextureNode>();nodes.image->set_filename(ccl::ustring(path));
   nodes.image->set_colorspace(LightColorspace(model,id));
   if(retained)LightImage(scene,nodes.image,id);else nodes.image->handle=domes.at(id).image->handle;
   nodes.image->set_projection(LightWord(model,id,12,0)?ccl::NODE_ENVIRONMENT_MIRROR_BALL:ccl::NODE_ENVIRONMENT_EQUIRECTANGULAR);
   auto *coordinates=direction();auto *combine=graph->create_node<ccl::CombineXYZNode>();
   const auto u=Vec(Data(model,d::Light,id,5)),v=Vec(Data(model,d::Light,id,6)),n=Vec(Data(model,d::Light,id,7));
   const bool flip=(LightWord(model,id,4,0)&d::lighting::Flip)!=0;
   const ccl::float3 basis[3]={(flip?-u:u)*side,-n*side,v*side};const char *axis[3]={"X","Y","Z"};
   for(unsigned i=0;i<3;++i)
   {
    nodes.basis[i]=graph->create_node<ccl::VectorMathNode>();nodes.basis[i]->set_math_type(ccl::NODE_VECTOR_MATH_DOT_PRODUCT);
    nodes.basis[i]->set_vector2(basis[i]);graph->connect(coordinates,nodes.basis[i]->input("Vector1"));
    graph->connect(nodes.basis[i]->output("Value"),combine->input(axis[i]));
   }
   graph->connect(combine->output("Vector"),nodes.image->input("Vector"));graph->connect(nodes.image->output("Color"),nodes.tint->input("Vector1"));
  }
  else if(!path.empty() && retained)Observe(cinecycles::diagnostic::Light,cinecycles::diagnostic::Warning,id,0,0,d::lighting::kImage,0,0,"Dome image unavailable on worker; uniform background retained: "+path);
  graph->connect(nodes.tint->output("Vector"),background->input("Color"));
  if(!emitter && !d::R32(Data(model,d::Light,id,11)))
  {
   auto *pathNode=graph->create_node<ccl::LightPathNode>();auto *subtract=graph->create_node<ccl::MathNode>();
   subtract->set_math_type(ccl::NODE_MATH_SUBTRACT);subtract->set_value1(1);nodes.cameraMask=subtract;
   graph->connect(pathNode->output("Is Camera Ray"),subtract->input("Value2"));graph->connect(subtract->output("Value"),background->input("Strength"));
  }
  if(combined)
  {auto *add=graph->create_node<ccl::AddClosureNode>();graph->connect(combined,add->input("Closure1"));graph->connect(background->output(emitter?"Emission":"Background"),add->input("Closure2"));combined=add->output("Closure");}
  else combined=background->output(emitter?"Emission":"Background");
  if(retained)retained->emplace(id,nodes);
 }
 if(combined)graph->connect(combined,graph->output()->input("Surface"));
 return graph;
}
void World(ccl::Scene& scene,const d::Model& model)
{
 d::U64 hash=14695981039346656037ull;unsigned count=0;
 for(const auto& [key,value]:model.fields)
  if(key.kind==d::Light && !key.field && d::R32(value->data()) && d::R32(Data(model,d::Light,key.id,4))==d::lighting::Dome && !DarkDome(model,key.id))
  {
   ++count;unsigned char identity[8];d::W64(identity,key.id);hash=d::Hash(identity,8,hash);
   for(unsigned f:{2u,5u,6u,7u,11u,d::lighting::kField,d::lighting::kImage,d::lighting::kSky,cinecycles::extra::kLightField})if(const auto *p=model.Get(d::Light,key.id,f))hash=d::Hash(p->data(),unsigned(p->size()),hash);
  }
 if(!count)
 {
  if(worldShader)
  {
   scene.background->set_shader(scene.default_background);scene.background->tag_update(&scene);
   scene.delete_node(worldObject);scene.delete_node(static_cast<ccl::Light*>(worldLight));scene.delete_node(worldShader);
   worldObject=nullptr;worldLight=nullptr;worldShader=nullptr;worldEditable.reset();domes.clear();worldHash=0;
  }
  return;
 }
 if(worldShader && hash==worldHash)return;
 if(!worldShader)
 {
  worldShader=scene.create_node<ccl::Shader>();worldLight=scene.create_node<ccl::BackgroundLight>();worldObject=scene.create_node<ccl::Object>();
  worldObject->set_geometry(worldLight);worldObject->set_is_shadow_catcher(true);
 }
 domes.clear();worldEditable=WorldGraph(scene,model,&domes);worldShader->set_graph(WorldGraph(scene,model,nullptr));worldShader->tag_update(&scene);
 ccl::array<ccl::Node*> shaders;shaders.push_back_slow(worldShader);worldLight->set_used_shaders(shaders);
  unsigned flags=0,bounces=0,firstFlags=~0u,firstBounces=~0u;bool mixed=false;
 for(const auto& [id,nodes]:domes)
 {
  (void)nodes;const unsigned current=LightWord(model,id,4,d::lighting::CastShadow|d::lighting::Mis)&
      (d::lighting::CastShadow|d::lighting::Mis|d::lighting::Caustics);
  const unsigned currentBounces=LightWord(model,id,8,1024);
  if(firstFlags==~0u){firstFlags=current;firstBounces=currentBounces;}
  else mixed=mixed||firstFlags!=current||firstBounces!=currentBounces;
  flags|=current;bounces=std::max(bounces,currentBounces);
 }
 {
  // World Light Group: the first Dome that names one (Cycles has one background light group).
  std::string group;
  for(const auto& [id,nodes]:domes){(void)nodes;if(const auto *g=model.Get(d::Light,id,cinecycles::extra::kLightField);g&&d::R32(g->data())){group=cinecycles::worker::extra_passes::LightGroupName(d::R32(g->data()));break;}}
  scene.background->set_lightgroup(ccl::ustring(group));worldObject->set_lightgroup(ccl::ustring(group));
 }
 worldLight->set_strength(ccl::make_float3(1,1,1));worldLight->set_use_mis((flags&d::lighting::Mis)!=0);
 worldLight->set_cast_shadow((flags&d::lighting::CastShadow)!=0);worldLight->set_use_caustics((flags&d::lighting::Caustics)!=0);
 worldLight->set_max_bounces(int(bounces));worldLight->set_map_resolution(1024);
 if(mixed)Observe(cinecycles::diagnostic::Light,cinecycles::diagnostic::Warning,0,0,0,12,0,0,"Dome sampling/shadow flags differ: combined World uses any enabled flag and maximum bounce limit (approximation).");
 worldLight->tag_update(&scene);worldObject->tag_update(&scene);
 scene.background->set_shader(worldShader);scene.background->set_use_shader(true);scene.background->tag_update(&scene);
 worldHash=hash;++lightUpdates;
}
