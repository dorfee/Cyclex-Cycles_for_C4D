// SPDX-License-Identifier: GPL-3.0-or-later
// User-triggered conversion only. SDK owns export, graph transactions and Undo.
#include "material_converter_exchange.inc"
#include "material_reader_graph.inc"
namespace convert
{
#include "material_converter_texture_set.inc"
#include "material_converter_color.inc"
template<typename T> maxon::Result<void> Set(const maxon::GraphNode& node, const char *name, const T& value)
{
 iferr_scope;
 const auto input=node.GetInputs().FindChild(maxon::Id(name)) iferr_return;
 if (!input.IsValid()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Converter target port missing."_s);
 input.SetPortValue(value) iferr_return;
 return maxon::OK;
}
static maxon::Result<void> Option(const maxon::GraphNode& node, const char *name, const char *value)
{
 iferr_scope;
 const auto id=maxon::InternedId::Create(value) iferr_return;
 Set(node,name,id) iferr_return;
 return maxon::OK;
}
static Bool Cancelled()
{
 auto *thread=GeGetEscTestThread();
 return thread && thread->TestBreak();
}
static maxon::Result<void> Connect(const maxon::GraphNode& from, const maxon::GraphNode& node, const char *name)
{
 iferr_scope;
 const auto input=node.GetInputs().FindChild(maxon::Id(name)) iferr_return;
 if (!from.IsValid() || !input.IsValid()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Converter target wire missing."_s);
 from.Connect(input) iferr_return;
 return maxon::OK;
}
static maxon::Result<maxon::GraphNode> Add(const maxon::nodes::NodesGraphModelRef& graph, const char *asset, const char *label)
{
 iferr_scope;
 const auto templ=maxon::nodes::NodesLib::LoadTemplate(maxon::AssetInterface::GetBuiltinRepository(),maxon::Id(asset)) iferr_return;
 const auto node=graph.AddChild(maxon::Id(),templ) iferr_return; // Public SDK chooses a unique UUID.
 node.SetValue(maxon::NODE::BASE::NAME,maxon::String(label)) iferr_return;
 return node;
}
struct ImageCache
{
 maxon::Url url;
 String colorspace,extension,interpolation;
 Vector scale,offset;
 Bool packed=false;
 maxon::GraphNode node;
};
static maxon::Result<maxon::GraphNode> Image(const maxon::nodes::NodesGraphModelRef& graph, const Field& field, maxon::BaseArray<ImageCache>& cache)
{
 iferr_scope;
 const Bool packed=field.data || field.channel=="R"_s || field.channel=="G"_s || field.channel=="B"_s;
 String color=field.colorspace;
 if (color=="auto"_s && field.data) color="non_color"_s;
 for (const auto& old:cache)
  if (old.url==field.image && old.colorspace==color && old.extension==field.extension && old.interpolation==field.interpolation && old.scale==field.uvScale && old.offset==field.uvOffset && old.packed==packed)
   return old.node;
 const auto image=Add(graph,"org.cinecycles.node.image",field.port) iferr_return;
 Set(image,"filename",field.image) iferr_return;
 const auto filePort=image.GetInputs().FindChild(maxon::Id("filename")) iferr_return;
 const auto stored=filePort.GetValue(maxon::DESCRIPTION::DATA::BASE::DEFAULTVALUE) iferr_return;
 if (!stored)
  return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Image URL was not retained by the target graph."_s);
 const auto retained=stored.GetValueOrDefault().Get<maxon::Url>() iferr_return;
 if (retained!=field.image)
  return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Image URL was not retained by the target graph."_s);
 Option(image,"interpolation",field.interpolation=="closest"_s?"closest":(field.interpolation=="cubic"_s?"cubic":(field.interpolation=="smart"_s?"smart":"linear"))) iferr_return;
 const char *space=color=="non_color"_s?"non_color":(color=="srgb"_s?"srgb":(color=="linear_srgb"_s?"linear_srgb":(color=="acescg"_s?"acescg":"auto")));
 Option(image,"colorspace",space) iferr_return;
 Option(image,"extension",field.extension=="clip"_s?"clip":(field.extension=="extend"_s?"extend":(field.extension=="mirror"_s?"mirror":"repeat"))) iferr_return;
 // Channel-packed maps never un-premultiply unrelated RGB data from alpha.
 if (packed)
  { Option(image,"alpha_mode","channel_packed") iferr_return; }
 if (field.uvScale!=Vector(1) || field.uvOffset!=Vector(0))
 {
  const auto context=Add(graph,"org.cinecycles.node.uv_context","Texture UV") iferr_return;
  Set(context,"scale",field.uvScale) iferr_return;
  Set(context,"offset",field.uvOffset) iferr_return;
  const auto output=context.GetOutputs().FindChild(maxon::Id("context")) iferr_return;
  Connect(output,image,"context") iferr_return;
 }
 cache.Append(ImageCache{field.image,color,field.extension,field.interpolation,field.uvScale,field.uvOffset,packed,image}) iferr_return;
 return image;
}
 #include "material_converter_expression.inc"
static maxon::Result<void> Fill(BaseMaterial *material, const Plan& plan, Bool standard)
{
 iferr_scope;
 auto *owner=static_cast<NodeMaterial *>(material);
 if (owner->HasSpace(kSpace)) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"An existing Cyclex graph is never overwritten."_s);
 Bool created=false,complete=false;
 finally
 {
  if (created && !complete)
  {
   iferr (owner->RemoveGraph(kSpace)) GePrint(String("Cyclex converter cleanup: ")+String(err.ToString()));
  }
 };
 owner->CreateEmptyGraph(kSpace) iferr_return;created=true;
 {
  const auto& graph=owner->GetGraph(kSpace) iferr_return;
  auto transaction=graph.BeginTransaction() iferr_return;
  PopulateSurface(graph,standard) iferr_return;
  maxon::GraphNode surface;
  maxon::GraphModelHelper::FindNodesByAssetId(graph,standard?kStandardSurface:kSurface,true,
   [&](const maxon::GraphNode& node)->Bool {surface=node;return false;}) iferr_return;
  if (!surface.IsValid()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Converted material has no Surface."_s);
  maxon::BaseArray<ImageCache> images;
  maxon::BaseArray<maxon::GraphNode> expressionOutputs;expressionOutputs.Resize(plan.expressions.GetCount()) iferr_return;
  maxon::GraphNode normalOutput,bumpNode;
  for (const auto& field:plan.fields)
  {
   if (field.normal && (field.normalStrength==0 || (field.expression<0 && field.image.IsEmpty() && field.value==Vector(.5,.5,1)))) continue;
   if (!field.normal && !field.bump)
   {
    if (field.color) { Set(surface,field.port,maxon::Color(field.value.x,field.value.y,field.value.z)) iferr_return; }
    else { Set(surface,field.port,Luminance(field.value)) iferr_return; }
   }
   if (field.expression<0 && field.image.IsEmpty() && !field.normal && !field.bump) continue;
   maxon::GraphNode output;
   if(field.expression>=0) { output=ExpressionOutput(graph,plan,field.expression,images,expressionOutputs) iferr_return; }
   else { if (field.image.IsPopulated())
   {
    const auto image=Image(graph,field,images) iferr_return;
    const char *port=field.channel=="A"_s?"alpha":(field.channel=="R"_s?"red":(field.channel=="G"_s?"green":(field.channel=="B"_s?"blue":(field.color || field.normal?"color":"value"))));
    output=image.GetOutputs().FindChild(maxon::Id(port)) iferr_return;
    if (!output.IsValid()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Converted image output port is missing; material was not published."_s);
   } }
   if(output.IsValid())
   {
    if (field.multiplier!=Vector(1) || field.offset!=Vector(0))
    {
     const auto adjust=Add(graph,"org.cinecycles.node.color_adjust","Texture multiplier / offset") iferr_return;
     Set(adjust,"input",maxon::Color(field.value.x,field.value.y,field.value.z)) iferr_return;
     Set(adjust,"multiplier",maxon::Color(field.multiplier.x,field.multiplier.y,field.multiplier.z)) iferr_return;
     Set(adjust,"offset",maxon::Color(field.offset.x,field.offset.y,field.offset.z)) iferr_return;
     Connect(output,adjust,"input") iferr_return;
     output=adjust.GetOutputs().FindChild(maxon::Id("color")) iferr_return;
    }
   }
   if (field.normal)
   {
    const auto normal=Add(graph,"org.cinecycles.node.normal_map","Surface Normal") iferr_return;
    Set(normal,"strength",field.normalStrength) iferr_return;
    Set(normal,"color",maxon::Color(field.value.x,field.value.y,field.value.z)) iferr_return;
    // Standard Surface exchange explicitly specifies OpenGL tangent-frame RGB.
    Option(normal,"convention",field.normalConvention=="directx"_s?"directx":"opengl") iferr_return;
    if (output.IsValid()) { Connect(output,normal,"color") iferr_return; }
    output=normal.GetOutputs().FindChild(maxon::Id("normal")) iferr_return;
   }
   if (field.image.IsPopulated() && !output.IsValid())
    return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Converted texture chain has no output; material was not published."_s);
   if (field.normal) normalOutput=output;
   else { if (field.bump)
   {
    bumpNode=Add(graph,"org.cinecycles.node.bump","Height -> Bump (approximate)") iferr_return;
    Set(bumpNode,"distance",Float(.1)) iferr_return;
    Set(bumpNode,"strength",field.normalStrength) iferr_return;
    Set(bumpNode,"invert",field.bumpInvert) iferr_return;
    if (output.IsValid()) { Connect(output,bumpNode,"height") iferr_return; }
   }
   else { if (output.IsValid()) { Connect(output,surface,field.port) iferr_return; } } }
  }
  if (bumpNode.IsValid())
  {
   if (normalOutput.IsValid()) { Connect(normalOutput,bumpNode,"base_normal") iferr_return; }
   normalOutput=bumpNode.GetOutputs().FindChild(maxon::Id("normal")) iferr_return;
  }
  if (normalOutput.IsValid()) { Connect(normalOutput,surface,"normal") iferr_return; }
  if (plan.subsurfaceRadiusSet) { Set(surface,"subsurface_radius",plan.subsurfaceRadius) iferr_return; }
  if (plan.displacement>=0)
  {
   const auto height=ExpressionOutput(graph,plan,plan.displacement,images,expressionOutputs) iferr_return;
   maxon::GraphNode output;
   maxon::GraphModelHelper::FindNodesByAssetId(graph,maxon::Id("org.cinecycles.node.material_output"),true,
    [&](const maxon::GraphNode& node)->Bool {output=node;return false;}) iferr_return;
   if (height.IsValid() && output.IsValid())
   {
    const auto displacement=Add(graph,"org.cinecycles.node.displacement","Displacement") iferr_return;
    Set(displacement,"scale",plan.displacementScale) iferr_return;
    Set(displacement,"midlevel",plan.displacementMidlevel) iferr_return;
    Connect(height,displacement,"height") iferr_return;
    const auto vector=displacement.GetOutputs().FindChild(maxon::Id("displacement")) iferr_return;
    Connect(vector,output,"displacement") iferr_return;
    Option(output,"displacement_method","both") iferr_return;
   }
  }
  // Preserve ambiguous/discarded source chains as connected recovery islands.
  // They are deliberately not attached to a guessed Surface input. Portable
  // starts only from plan.fields, so these images never enter the worker.
  for(const auto& branch:plan.retainedBranches)
  {
   const auto source=ExpressionOutput(graph,plan,branch.expression,images,expressionOutputs) iferr_return;
   if(!source.IsValid())continue;
   const auto marker=Add(graph,"org.cinecycles.node.color_adjust","Retained source branch") iferr_return;
   marker.SetValue(maxon::NODE::BASE::NAME,static_cast<const maxon::String&>(branch.path)) iferr_return;
   Set(marker,"multiplier",maxon::Color(1)) iferr_return;Set(marker,"offset",maxon::Color(0)) iferr_return;
   Connect(source,marker,"input") iferr_return;
  }
  // Keep every source file, including inactive/unmapped inputs. The IPR
  // exporter follows connected nodes only, so these do not compile shaders.
  for (const auto& source:plan.sourceImages)
  {
   Bool retained=false;
   // Inventory uses canonical paths; connected nodes can retain relative URLs.
   for (const auto& existing : images)
   {
    if (SourceImageReference(plan, existing.url) == source.url)
    {
     retained = true;
     break;
    }
   }
   if (retained) continue;
   Field loose;loose.port="Unconnected source image";loose.image=source.url;loose.colorspace=source.colorspace;loose.data=source.colorspaceIsData;
   const auto node=Image(graph,loose,images) iferr_return;
   const String label=String("Unconnected / ")+ImageDisplayName(source.url)+String(" / ")+source.label.SubStr(0,Min(Int(120),source.label.GetLength()));
   node.SetValue(maxon::NODE::BASE::NAME,maxon::String(label)) iferr_return;
  }
  transaction.Commit() iferr_return;
 }
 maxon::NodePath end;owner->GetMaterialNodePath(kSpace,end) iferr_return;
 if (end.IsEmpty()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Converted graph has no end node."_s);
 complete=true;
 return maxon::OK;
}
enum class Action : Int32 { AddSpace=0, CopyOnly=1, CopyAndAssign=2 };
MAXON_ENUM_LIST(Action);
static String ResultName(Action action,Bool standard=true)
{
 const String family=standard?String("«Cyclex» "):String("«Cycles (Blender names)» ");
 switch(action)
 {
  case Action::AddSpace:return family+String("graph inside source");
  case Action::CopyOnly:return family+String("copies only, no reassign");
  case Action::CopyAndAssign:return family+String("copies + reassign Material Tags");
 }
 return "Invalid result"_s;
}
struct Options
{
 Bool native=false; // Target Standard Render (material_converter_standard.inc).
 Bool standard=true,all=true,strict=false,textureNames=true,applyGuessed=true,rereadSource=false;
 Bool lightTags=true,cameraTags=true,switchRenderer=true,objectTags=false,copyRenderSettings=true;
 Bool displacementTags=true; // Subdivide objects that use a converted material with displacement.
 Action action=Action::AddSpace;
 TextureColorPolicy colorPolicy=TextureColorPolicy::Auto;
};
struct Assignment { TextureTag *tag=nullptr;BaseMaterial *oldMaterial=nullptr,*replacement=nullptr; };
static Bool AppliesShading(const Plan& plan) {return !plan.imagesOnly || (plan.textureSet && plan.applyTextureSet); }
static maxon::Result<void> GatherTags(BaseObject *object, const maxon::BaseArray<Plan>& plans, maxon::BaseArray<Assignment>& tags, UInt32 depth=0)
{
 iferr_scope;
 if (depth>1024) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Object hierarchy too deep for material reassignment."_s);
 for (;object;object=object->GetNext())
 {
  for (BaseTag *tag=object->GetFirstTag();tag;tag=tag->GetNext())
  {
   if (!tag->IsInstanceOf(Ttexture)) continue;
   auto *texture=static_cast<TextureTag *>(tag);
   for (const auto& plan:plans) { if (plan.prepared && AppliesShading(plan) && texture->GetMaterial()==plan.source)
   {tags.Append(Assignment{texture,plan.source,plan.prepared}) iferr_return;break;} }
  }
  GatherTags(object->GetDown(),plans,tags,depth+1) iferr_return;
 }
 return maxon::OK;
}
// The converter owns only detached new tags until the common publication Undo.
// Walk authored document objects, never generated caches or the editor camera.
#include "material_converter_object.inc"
struct SceneTagPlan
{
 BaseObject *host=nullptr;
 BaseTag *rsSource=nullptr,*prepared=nullptr;
 Int32 type=0;
 Bool inserted=false,subdivide=false;
};
struct SceneTagCounts { Int lights=0,lightExisting=0,cameras=0,cameraExisting=0,objects=0,objectExisting=0,objectReady=0,pyro=0,
 portals=0,tileOff=0,sided=0,seamless=0,mixed=0; };
// Material Tags stay as authored. Report what the renderer draws from them: Tile off and Side as tag
// layers over the tag beneath, Seamless as mirrored tiles; Mix Textures is not supported (magenta).
static void AuditMaterialTags(BaseObject *object,SceneTagCounts& counts,String& report)
{
 for(BaseTag *tag=object->GetFirstTag();tag;tag=tag->GetNext())
 {
  if(!tag->IsInstanceOf(Ttexture) || !static_cast<TextureTag*>(tag)->GetMaterial())continue;
  if(lux::Integer(*tag,TEXTURETAG_TILE)==0)++counts.tileOff;
  if(lux::Integer(*tag,TEXTURETAG_SIDE)!=TEXTURETAG_SIDE_FRONTANDBACK)++counts.sided;
  if(lux::Integer(*tag,TEXTURETAG_SEAMLESS)!=0)++counts.seamless;
  if(lux::Integer(*tag,TEXTURETAG_MIX)!=0)
  {
   ++counts.mixed;
   report+=object->GetName()+String(" [MATERIAL TAG UNSUPPORTED] '")+tag->GetName()+String("': Mix Textures is not supported; the binding renders magenta.\n");
  }
 }
}
static maxon::Result<void> GatherSceneTags(BaseObject *object,const Options& options,
 maxon::BaseArray<SceneTagPlan>& tags,SceneTagCounts& counts,String& report,UInt32 depth=0)
{
 iferr_scope;
 if(depth>1024)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Object hierarchy too deep for camera/light tag preparation."_s);
 for(;object;object=object->GetNext())
 {
  Int32 type=0;
  const Bool camera=object->IsInstanceOf(Ocamera)||object->IsInstanceOf(Orscamera);
  AuditMaterialTags(object,counts,report);
  if(object->IsInstanceOf(Orslight) && LightInteger(*object,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PORTAL)++counts.portals;
  if(options.cameraTags && camera){type=kCinecyclesCameraTagId;++counts.cameras;}
  else if(options.lightTags && IsSceneLight(object)){type=kCinecyclesLightTagId;++counts.lights;}
  if(type)
  {
   if(object->GetTag(type))
   {if(type==kCinecyclesCameraTagId)++counts.cameraExisting;else ++counts.lightExisting;}
   else
   {auto& plan=tags.Append() iferr_return;plan.host=object;plan.type=type;}
  }
  if(options.objectTags)
  {
   BaseTag *rs=nullptr;Int count=0;
   for(auto *tag=object->GetFirstTag();tag;tag=tag->GetNext())if(tag->IsInstanceOf(Trsobject)){rs=tag;++count;}
   if(rs)
   {
    ++counts.objects;
    if(camera || IsSceneLight(object))report+=object->GetName()+String(" [RS OBJECT SKIP] Camera/light owner is not supported by Cyclex Object Tag.\n");
    else if(object->GetTag(kCinecyclesObjectTagId)){++counts.objectExisting;report+=object->GetName()+String(" [RS OBJECT SKIP] Existing Cyclex Object tag retained.\n");}
    else if(count!=1 || rs->GetFirstCTrack())
     report+=object->GetName()+String(" [RS OBJECT SKIP] Multiple or animated RS tags require manual conversion; no static flattening.\n");
    else {auto& plan=tags.Append() iferr_return;plan.host=object;plan.type=kCinecyclesObjectTagId;plan.rsSource=rs;++counts.objectReady;}
   }
  }
  // Pyro Output renders through the Cyclex Object tag Volume group (step, precision);
  // the converter adds one with defaults unless the object already has (or gets) a tag.
  if(object->IsInstanceOf(Opyro) && !object->GetTag(kCinecyclesObjectTagId))
  {
   Bool pending=false;
   for(const auto& plan:tags)pending=pending||(plan.host==object && plan.type==kCinecyclesObjectTagId);
   if(!pending)
   {auto& plan=tags.Append() iferr_return;plan.host=object;plan.type=kCinecyclesObjectTagId;++counts.pyro;report+=object->GetName()+String(" [PYRO] new Cyclex Object tag (Volume defaults).\n");}
  }
  GatherSceneTags(object->GetDown(),options,tags,counts,report,depth+1) iferr_return;
 }
 return maxon::OK;
}
// True displacement needs Cycles subdivision on the object. For each authored object whose
// Material Tag uses a converted material with displacement: add a Cyclex Object tag with
// Linear subdivision (pixel dicing), or enable Linear on an existing tag whose subdivision is
// None. Linear keeps the authored shape (RS Smooth Subdivision is off by default as well).
static maxon::Result<void> GatherDisplacementTags(BaseObject *object,const maxon::BaseArray<Plan>& plans,
 maxon::BaseArray<SceneTagPlan>& tags,maxon::BaseArray<BaseTag*>& existing,Int& added,String& report,UInt32 depth=0)
{
 iferr_scope;
 if(depth>1024)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Object hierarchy too deep for displacement tags."_s);
 for(;object;object=object->GetNext())
 {
  Bool displaced=false;
  for(BaseTag *tag=object->GetFirstTag();tag && !displaced;tag=tag->GetNext())
  {
   if(!tag->IsInstanceOf(Ttexture))continue;
   const BaseMaterial *material=static_cast<TextureTag*>(tag)->GetMaterial();
   for(const auto& plan:plans)if(plan.supported && plan.displacement>=0 && plan.source==material){displaced=true;break;}
  }
  if(displaced && !object->IsInstanceOf(Ocamera) && !IsSceneLight(object))
  {
   BaseTag *current=object->GetTag(kCinecyclesObjectTagId);
   SceneTagPlan *pending=nullptr;
   for(auto& plan:tags)if(plan.host==object && plan.type==kCinecyclesObjectTagId){pending=&plan;break;}
   if(current)
   {
    if(current->GetDataInstanceRef().GetInt32(CC_OBJECT_SUBD_TYPE,CC_OBJECT_SUBD_TYPE_NONE)==CC_OBJECT_SUBD_TYPE_NONE)
    {existing.Append(current) iferr_return;report+=object->GetName()+String(" [DISPLACEMENT] existing Cyclex Object tag: Subdivision None -> Linear.\n");}
   }
   else if(pending){pending->subdivide=true;report+=object->GetName()+String(" [DISPLACEMENT] mapped RS Object tag keeps its tessellation, else Linear.\n");}
   else
   {
    auto& plan=tags.Append() iferr_return;plan.host=object;plan.type=kCinecyclesObjectTagId;plan.subdivide=true;++added;
    report+=object->GetName()+String(" [DISPLACEMENT] new Cyclex Object tag, Subdivision Linear, pixel dicing 1.\n");
   }
  }
  GatherDisplacementTags(object->GetDown(),plans,tags,existing,added,report,depth+1) iferr_return;
 }
 return maxon::OK;
}
static maxon::Result<void> Convert(BaseDocument *doc, const Options& options, Bool apply, String& report,ConversionReport& result)
{
 iferr_scope;
 if (!doc || !GeIsMainThreadAndNoDrawThread()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Conversion requires the main thread outside drawing."_s);
 StopAllThreads();
 maxon::BaseArray<Plan> plans;Int skipped=0;
 maxon::BaseArray<SceneTagPlan> sceneTags;
 SceneTagCounts sceneTagCounts;
 RenderData *originalRenderData=options.switchRenderer?doc->GetActiveRenderData():nullptr;
 RenderData *renderData=originalRenderData,*preparedRenderData=nullptr;
 Bool renderDataInserted=false;
 const Bool copyRenderData=options.switchRenderer && options.copyRenderSettings;
 if(options.switchRenderer && !renderData)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"No active Render Settings; the scene was not changed."_s);
 BaseVideoPost *preparedSettings=nullptr;
 Bool settingsInserted=false;
 finally
 {
  for(auto& plan:plans)if(plan.prepared && !plan.prepared->GetDocument())BaseMaterial::Free(plan.prepared);
  for(auto& plan:sceneTags)if(plan.prepared && !plan.inserted)BaseTag::Free(plan.prepared);
  if(preparedSettings && !settingsInserted)BaseVideoPost::Free(preparedSettings);
  if(preparedRenderData && !renderDataInserted)RenderData::Free(preparedRenderData);
  StatusClear();
 };
 if(copyRenderData)
 {
  preparedRenderData=static_cast<RenderData*>(originalRenderData->GetClone(COPYFLAGS::NO_HIERARCHY,nullptr));
  if(!preparedRenderData)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  preparedRenderData->DelBit(BIT_ACTIVERENDERDATA);
  preparedRenderData->SetName(originalRenderData->GetName()+String(" [Cyclex]"));renderData=preparedRenderData;
 }
 BaseVideoPost *renderSettings=nullptr;
 if(renderData)for(auto *vp=renderData->GetFirstVideoPost();vp;vp=vp->GetNext())if(vp->GetType()==kCinecyclesRendererId){renderSettings=vp;break;}
 const Bool selectRenderer=renderData && renderData->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE)!=kCinecyclesRendererId;
 const Bool createSettings=options.switchRenderer && !renderSettings;
 const Bool enableSettings=renderSettings && renderSettings->GetBit(BIT_VPDISABLED);
 const Bool rendererWork=copyRenderData||selectRenderer||createSettings||enableSettings;
 AutoAlloc<AtomArray> selected;
 if (!selected) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 doc->GetActiveMaterials(*selected);
 const Bool materialsChosen=options.all?doc->GetFirstMaterial()!=nullptr:selected->GetCount()!=0;
 if(materialsChosen && !g_spaceReady) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,
     String("Cyclex node space initialization failed at ")+String(g_spaceInitStep)+String(": ")+String(g_spaceInitError)+
     String(". Check the installed res/nodes database; source materials and assignments were not changed."));
 report="Cyclex Scene Converter\nSurface values + image references; native classic slots are audited after SDK export.\nRequests image references only; pixel baking is not implemented here. RS height displacement is transferred (method Both); Volume/AOVs and animation are not; Take/XRef overrides are not rewritten.\n"_s;
 report+=String("Options: target=")+String(options.standard?"Cyclex":"Cycles (Blender names)")+
  String(" scope=")+String(options.all?"all":"selected")+String(" publication=")+ResultName(options.action,options.standard)+
  String(" strict=")+String::IntToString(options.strict?1:0)+String(" filename_guess=")+String::IntToString(options.textureNames?1:0)+
  String(" apply_guessed=")+String::IntToString(options.applyGuessed?1:0)+String(" reread_source=")+String::IntToString(options.rereadSource?1:0)+
  String(" light_tags=")+String::IntToString(options.lightTags?1:0)+String(" camera_tags=")+String::IntToString(options.cameraTags?1:0)+
  String(" switch_renderer=")+String::IntToString(options.switchRenderer?1:0)+
  String(" texture_input=")+String(options.colorPolicy==TextureColorPolicy::Source?"source":"auto")+String("\n");
 result.summary=String(apply?"Conversion requested":"Analysis only; scene unchanged")+
  String("\nTexture input: ")+String(options.colorPolicy==TextureColorPolicy::Source?"from source node":"Auto")+
  String("; data maps use Non-Color. No extra gamma or display transform is baked.\n");
 report+=options.switchRenderer?
  (rendererWork?String("Renderer: prepare/select Cyclex on Convert; existing Cyclex settings are retained.\n"):
                String("Renderer: Cyclex already selected and ready; no change needed.\n")):
  String("Renderer: switch option is off.\n");
 GatherSceneTags(doc->GetFirstObject(),options,sceneTags,sceneTagCounts,report) iferr_return;
 for(auto& tag:sceneTags)if(tag.rsSource)
 {
  tag.prepared=BaseTag::Alloc(tag.type);if(!tag.prepared)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  PrepareRsObjectTag(tag.rsSource,tag.prepared,report) iferr_return;
 }
 report+=String("Render Settings destination: ")+String(!options.switchRenderer?"unchanged":(copyRenderData?"copy current, switch copy to Cyclex, activate copy":"current settings"))+String("\n");
 report+=String("RS Object tags found: ")+String::IntToString(sceneTagCounts.objects)+String("; existing Cyclex preserved: ")+String::IntToString(sceneTagCounts.objectExisting)+String("\n");
 report+=String("Scene tags (all document lights/cameras): Light new=")+String::IntToString(sceneTagCounts.lights-sceneTagCounts.lightExisting)+
  String(" existing=")+String::IntToString(sceneTagCounts.lightExisting)+String("; Camera new=")+String::IntToString(sceneTagCounts.cameras-sceneTagCounts.cameraExisting)+
  String(" existing=")+String::IntToString(sceneTagCounts.cameraExisting)+String(". Light/Camera Override groups OFF; existing tags unchanged.\n");
 if(sceneTagCounts.portals)
  report+=String("RS portal lights: ")+String::IntToString(sceneTagCounts.portals)+
   String(". Kept as authored: each adds the World light it looks at, times Multiplier, like the source portal. Light tag Override > Portal Behaviour switches one to a Cycles portal that only guides sampling.\n");
 if(sceneTagCounts.tileOff || sceneTagCounts.sided || sceneTagCounts.seamless || sceneTagCounts.mixed)
  report+=String("Material Tags kept as authored: Tile off=")+String::IntToString(sceneTagCounts.tileOff)+String(" Side Front/Back=")+
   String::IntToString(sceneTagCounts.sided)+String(" (drawn as layers over the tag beneath); Seamless=")+String::IntToString(sceneTagCounts.seamless)+
   String(" (mirrored tiles); Mix Textures=")+String::IntToString(sceneTagCounts.mixed)+String(" (unsupported, magenta).\n");
 if(!materialsChosen)report+="No materials in the chosen scope; enabled scene-tag preparation can still run.\n"_s;
 maxon::BaseArray<AssetEntry> sourceAssets;
 Filename lastAssetPath;
 const auto assetResult=materialsChosen?GetAllAssets(doc,false,sourceAssets,lastAssetPath,
  ASSETDATA_FLAG::TEXTURESONLY|ASSETDATA_FLAG::NOSUBSTANCES|ASSETDATA_FLAG::MULTIPLEUSE|
  ASSETDATA_FLAG::DONOTRESOLVE|ASSETDATA_FLAG::CURRENTTAKEONLY):GETALLASSETSRESULT::OK;
 if (assetResult==GETALLASSETSRESULT::FAILED)
  report+="[!] SDK asset inventory failed; owned classic Bitmaps are still inspected. Node-provider resources may be incomplete.\n"_s;
 for (BaseMaterial *material=doc->GetFirstMaterial();material;material=material->GetNext())
 {
  Bool chosen=options.all;
  for (Int32 i=0;!chosen && i<selected->GetCount();++i) chosen=selected->GetIndex(i)==material;
  if (!chosen) continue;
  if(static_cast<NodeMaterial*>(material)->HasSpace(kSpace))
  {
   if(!options.rereadSource || options.action==Action::AddSpace)
   {++skipped;report+=String("[SKIP] ")+material->GetName()+String(": existing Cyclex graph preserved. To recover wires, enable retained-source reconversion with a Copies result mode.\n");continue;}
   const auto spaces=material->GetAllNimbusRefs() iferr_return;Bool retained=false;
   for(const auto& space:spaces)if(space.GetKey()!=kSpace)retained=true;
   if(!retained)
   {++skipped;report+=String("[SKIP] ")+material->GetName()+String(": no retained foreign source graph; use the original/source backup material.\n");continue;}
  }
  if (Cancelled()) {result.cancelled=true;result.summary="Cancelled before publication; scene unchanged."_s;report+=result.summary+String("\n");return maxon::OK;}
  auto& plan=plans.Append() iferr_return;plan.source=material;
  StatusSetText(String("Cyclex: ")+material->GetName());
  const auto read=[&]() -> maxon::Result<void>
  {
   iferr_scope;
   CollectSourceImages(plan,sourceAssets) iferr_return;
   ReadMaterial(plan) iferr_return;
   return maxon::OK;
  };
  iferr (read())
  {
   if (err.IsInstanceOf<maxon::OutOfMemoryError>()) return err;
   plan.supported=false;Issue(plan,String("Export failed: ")+String(err.ToString()));
  }
  RememberTextureSpaces(plan);
  const Bool strictFallback=options.strict && plan.supported && plan.issues;
  if ((!plan.supported || strictFallback) && plan.sourceImages.IsPopulated()) ImagesOnly(plan);
  if (strictFallback)
   plan.details+="  [STRICT FALLBACK] Supported inputs discarded by the selected strict policy. Disable strict mode to retain the shared reader's partial PBR result.\n"_s;
  if (options.textureNames) { ConnectTextureSet(plan) iferr_return; }
  const Bool colorReady=ApplyTextureColorPolicy(plan,options.colorPolicy,result) iferr_return;
  if(!colorReady)plan.supported=false;
  plan.applyTextureSet=plan.textureSet && options.applyGuessed;
  if(plan.textureSet)plan.details+=plan.applyTextureSet?
   String("  [PUBLICATION] Guessed PBR follows the selected Result mode; source node graphs are retained; in-source Undo restores the pre-conversion material.\n"):
   String("  [PUBLICATION] Guessed PBR copy will remain unassigned (Apply guessed PBR is off).\n");
  for (const auto& image:plan.sourceImages)
   plan.details+=String("  [SOURCE IMAGE] ")+image.label+String(" <- ")+String(image.url.GetUrl())+String("\n");
  report+=String(!colorReady?"[BLOCKED COLOR SPACE] ":(plan.textureSet?"[TEXTURE SET APPROXIMATION] ":(plan.imagesOnly?"[IMAGES ONLY] ":(plan.supported && (!options.strict || !plan.issues)?"[READY] ":"[SKIP] "))))+material->GetName()+
   String(" | type=")+String::IntToString(material->GetType())+String(" space=")+String(plan.space.ToString())+String(" | connected image inputs=")+String::IntToString(plan.imageCount)+String(" | collected files=")+String::IntToString(plan.sourceImages.GetCount())+String("\n")+plan.details;
 }
 Int ready=0;
 for (auto& plan:plans)
 {
  if (!plan.supported || (options.strict && plan.issues && !plan.imagesOnly)) {++skipped;continue;}
  if(options.action==Action::AddSpace && !AppliesShading(plan))
  {
   ++skipped;plan.supported=false;
   report+=String("[SKIP] ")+plan.source->GetName()+String(": images-only fallback cannot provide a source Surface. Choose a Copies result to retain loose images, or explicitly enable guessed PBR. Source unchanged.\n");
   continue;
  }
  ++ready;
  if (!apply) continue;
  // Preflight the target graph on a detached material for every result mode.
  // In-source mode never inserts this temporary card or a source-backup card.
  // The complete original is retained by the publication CHANGE Undo below.
  plan.prepared=BaseMaterial::Alloc(Mmaterial);
  if (!plan.prepared) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  Fill(plan.prepared,plan,options.standard) iferr_return;
  {
   // Shader-ball queue hint: total texture file size (MB) of this material. Read later
   // from the material container by the preview prefetch, so no graph walk is needed.
   Int64 bytes=0;
   for(const auto& image:plan.sourceImages)
   {
    iferr(const auto stream=image.url.OpenInputStream()) {continue;}
    else {iferr(const Int64 n=stream.GetStreamLength()) {} else {bytes+=Max(Int64(0),n);}}
   }
   plan.prepared->GetDataInstanceRef().SetInt32(kCyclexBallCostId,Int32(Min(bytes>>20,Int64(LIMIT<Int32>::MAX))));
  }
  plan.prepared->SetLayerObject(plan.source->GetLayerObject(doc));
  plan.prepared->SetName(plan.source->GetName()+(options.standard?String(" [Cyclex]"):String(" [Cycles (Blender names)]"))+(plan.textureSet?String(" [texture set]"):(plan.imagesOnly?String(" [images only]"):String())));
 }
 maxon::BaseArray<BaseTag*> subdivideExisting;Int displacementTags=0;
 if(options.displacementTags)
 {
  GatherDisplacementTags(doc->GetFirstObject(),plans,sceneTags,subdivideExisting,displacementTags,report) iferr_return;
  report+=String("Displacement objects: new Cyclex Object tags=")+String::IntToString(displacementTags)+
   String("; existing tags switched to Linear=")+String::IntToString(subdivideExisting.GetCount())+
   String(". Detail: Cyclex Object > Subdivision > Dicing Scale (px, smaller = finer); limits in Render Settings > Performance.\n");
 }
 result.summary+=String("Ready materials: ")+String::IntToString(ready)+String("; skipped: ")+String::IntToString(skipped)+
  String("\nMissing Light tags: ")+String::IntToString(sceneTagCounts.lights-sceneTagCounts.lightExisting)+
  String("; Camera tags: ")+String::IntToString(sceneTagCounts.cameras-sceneTagCounts.cameraExisting)+String("; Light/Camera Override groups OFF.\nRS Object tags ready: ")+String::IntToString(sceneTagCounts.objectReady)+String("\n");
 if (!apply || (!ready && sceneTags.IsEmpty() && subdivideExisting.IsEmpty() && !rendererWork))
 {report+=String("Ready materials: ")+String::IntToString(ready)+String("; ready new tags: ")+String::IntToString(sceneTags.GetCount())+
   String("; skipped materials: ")+String::IntToString(skipped)+String("; scene unchanged.\n");return maxon::OK;}
 for(auto& plan:sceneTags)
 {
  if(!plan.prepared)plan.prepared=BaseTag::Alloc(plan.type); // RS imports were prepared during Analyze-compatible preflight.
  if(!plan.prepared)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  if(plan.subdivide)
  {
   auto& data=plan.prepared->GetDataInstanceRef();
   if(data.GetInt32(CC_OBJECT_SUBD_TYPE,CC_OBJECT_SUBD_TYPE_NONE)==CC_OBJECT_SUBD_TYPE_NONE)
    data.SetInt32(CC_OBJECT_SUBD_TYPE,CC_OBJECT_SUBD_TYPE_LINEAR);
  }
 }
 if(createSettings)
 {
  preparedSettings=BaseVideoPost::Alloc(kCinecyclesRendererId); // Existing renderer Init owns new-profile defaults.
  if(!preparedSettings)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 }
 if(copyRenderData)
 {
  if(preparedSettings){renderData->InsertVideoPostLast(preparedSettings);preparedSettings=nullptr;}
  if(renderSettings)renderSettings->DelBit(BIT_VPDISABLED);
  renderData->GetDataInstanceRef().SetInt32(RDATA_RENDERENGINE,kCinecyclesRendererId);
 }
 maxon::BaseArray<Assignment> tags;
 if (options.action==Action::CopyAndAssign) { GatherTags(doc->GetFirstObject(),plans,tags) iferr_return; }
 if (Cancelled()) {result.cancelled=true;result.summary="Cancelled before publication; scene unchanged."_s;report+=result.summary+String("\n");return maxon::OK;}
 if (!doc->StartUndo()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Cannot start conversion Undo group."_s);
 Bool undoOpen=true,changed=false; Int undoCount=0;
 finally {if (undoOpen) doc->EndUndo();if (changed) EventAdd();};
 // Publication contains no export, image I/O or cancellation points.
 // On any failure roll back this group, never an earlier user action.
 const auto insertPrepared=[&](Plan& plan) -> maxon::Result<void>
 {
  iferr_scope;
  doc->InsertMaterial(plan.prepared);
  if (!doc->AddUndo(UNDOTYPE::NEWOBJ,plan.prepared))
  {plan.prepared->Remove();return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);}
  ++undoCount;plan.inserted=true;changed=true;plan.prepared->Message(MSG_UPDATE);plan.prepared->Update(false,true);
  return maxon::OK;
 };
 const auto publish=[&]() -> maxon::Result<void>
 {
  iferr_scope;
  for (auto& plan:plans)
  {
   if (!plan.supported || (options.strict && plan.issues && !plan.imagesOnly)) continue;
   if (options.action==Action::AddSpace && AppliesShading(plan))
   {
    if (!doc->AddUndo(UNDOTYPE::CHANGE,plan.source)) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
    ++undoCount;changed=true;
    Fill(plan.source,plan,options.standard) iferr_return;
    // Same shader-ball queue hint as the copies (computed on the preflight card); in Undo.
    if(plan.prepared) plan.source->GetDataInstanceRef().SetInt32(kCyclexBallCostId,plan.prepared->GetDataInstanceRef().GetInt32(kCyclexBallCostId,-1));
    plan.sourceEdited=true;
    plan.source->Message(MSG_UPDATE);
    plan.source->Update(false,true);
   }
   else
   {
    insertPrepared(plan) iferr_return;
   }
  }
  for (const auto& item:tags)
  {
   if (!doc->AddUndo(UNDOTYPE::CHANGE,item.tag)) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
   ++undoCount;item.tag->SetMaterial(item.replacement);item.tag->Message(MSG_UPDATE);
  }
  for(BaseTag *tag:subdivideExisting)
  {
   if(!doc->AddUndo(UNDOTYPE::CHANGE_SMALL,tag))return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
   ++undoCount;changed=true;
   tag->GetDataInstanceRef().SetInt32(CC_OBJECT_SUBD_TYPE,CC_OBJECT_SUBD_TYPE_LINEAR);tag->Message(MSG_UPDATE);
  }
  for(auto& plan:sceneTags)
  {
   plan.host->InsertTag(plan.prepared);
   if(!doc->AddUndo(UNDOTYPE::NEWOBJ,plan.prepared))
   {plan.prepared->Remove();return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);}
   ++undoCount;plan.inserted=true;changed=true;plan.prepared->Message(MSG_UPDATE);
  }
  if(preparedSettings)
  {
   renderData->InsertVideoPostLast(preparedSettings);
   if(!doc->AddUndo(UNDOTYPE::NEWOBJ,preparedSettings))
   {preparedSettings->Remove();return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);}
   ++undoCount;settingsInserted=true;changed=true;preparedSettings->Message(MSG_UPDATE);
  }
  if(enableSettings && !copyRenderData)
  {
   if(!doc->AddUndo(UNDOTYPE::BITS,renderSettings))return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
   ++undoCount;changed=true;renderSettings->DelBit(BIT_VPDISABLED);renderSettings->Message(MSG_UPDATE);
  }
  if(selectRenderer && !copyRenderData)
  {
   // Container-only Undo preserves VideoPost ownership and the previous renderer.
   if(!doc->AddUndo(UNDOTYPE::CHANGE_SMALL,renderData))return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
   ++undoCount;changed=true;
   renderData->GetDataInstanceRef().SetInt32(RDATA_RENDERENGINE,kCinecyclesRendererId);
   renderData->Message(MSG_UPDATE);
  }
  if(copyRenderData)
  {
   if(!doc->AddUndo(UNDOTYPE::BITS,originalRenderData))return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
   ++undoCount;
   doc->InsertRenderDataLast(preparedRenderData);
   if(!doc->AddUndo(UNDOTYPE::NEWOBJ,preparedRenderData)){preparedRenderData->Remove();return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);}
   ++undoCount;renderDataInserted=true;changed=true;
   doc->SetActiveRenderData(preparedRenderData);preparedRenderData->Message(MSG_UPDATE);
  }
  return maxon::OK;
 };
 iferr (publish())
 {
  doc->EndUndo();undoOpen=false;
  const Bool restored=!undoCount || doc->DoUndo();
  // Undo may have freed inserted copies. Detached, not-yet-inserted copies
  // remain owned by the outer finally and must still be freed there.
  for (auto& plan:plans) if (plan.inserted) {plan.prepared=nullptr;plan.inserted=false;}
  for(auto& plan:sceneTags)if(plan.inserted)plan.prepared=nullptr;
  if(settingsInserted)preparedSettings=nullptr;
  if(renderDataInserted){preparedRenderData=nullptr;if(restored)doc->SetActiveRenderData(originalRenderData);}
  report+=restored?String("Publication failed; this conversion was rolled back.\n"):
   String("Publication failed and automatic rollback failed. Check the document before saving.\n");
  return err;
 }
 doc->EndUndo();undoOpen=false;
 Int edited=0,assigned=0,unassigned=0,guessedApplied=0,imagesOnly=0;
 for (auto& plan:plans)
 {
  if(!plan.inserted && !plan.sourceEdited)continue;
  Bool reassigned=false;for(const auto& item:tags)if(item.replacement==plan.prepared){reassigned=true;break;}
  const Bool inside=plan.sourceEdited;
  if(inside)++edited;else if(reassigned)++assigned;else ++unassigned;
  if(plan.textureSet && (inside || reassigned))++guessedApplied;
  if(plan.imagesOnly && !plan.textureSet)++imagesOnly;
 }
 for (auto& plan:plans) if(plan.inserted) plan.prepared=nullptr; // Document owns inserted copies; finally frees detached preflight cards.
 for(auto& plan:sceneTags)if(plan.inserted)plan.prepared=nullptr; // Document owns inserted tags.
 if(settingsInserted)preparedSettings=nullptr; // RenderData owns the new settings node.
 if(renderDataInserted)preparedRenderData=nullptr;
 result.summary+=String("Render Settings: ")+String(!options.switchRenderer?"unchanged":(copyRenderData?"Cyclex copy activated; original retained":"updated current"))+String("\n");
 report+=String("Cyclex Object tags added: ")+String::IntToString(sceneTagCounts.objectReady)+String(" from RS, ")+String::IntToString(sceneTagCounts.pyro)+String(" on Pyro Output (see per-object skips / mapping).\n");
 if(options.switchRenderer)report+="Cyclex Renderer selected; renderer/settings changes share this conversion Undo.\n"_s;
 report+=String("Added Light tags: ")+String::IntToString(sceneTagCounts.lights-sceneTagCounts.lightExisting)+
  String("; Camera tags: ")+String::IntToString(sceneTagCounts.cameras-sceneTagCounts.cameraExisting)+String("; all new Override groups OFF.\n");
 result.changed=changed;
 result.summary+=String("Published: edited originals=")+String::IntToString(edited)+String("; assigned copies=")+String::IntToString(assigned)+
  String("; unassigned copies=")+String::IntToString(unassigned)+String("; Material Tags reassigned=")+String::IntToString(tags.GetCount())+String(". One Undo restores this launch.\n");
 report+=String("Outcomes: edited originals=")+String::IntToString(edited)+String("; assigned copies=")+String::IntToString(assigned)+
  String("; unassigned copies=")+String::IntToString(unassigned)+String("; applied guessed PBR=")+String::IntToString(guessedApplied)+
  String("; images-only copies=")+String::IntToString(imagesOnly)+String("; skipped=")+String::IntToString(skipped)+String("\n");
 report+=String("Converted: ")+String::IntToString(ready)+String("; reassigned Material Tags: ")+String::IntToString(tags.GetCount())+
  String(options.action==Action::AddSpace?". Source cards and Material Tags retained; Undo restores pre-conversion source state.\n":". Original materials retained. Undo restores this launch.\n");
 return maxon::OK;
}
#include "material_converter_standard.inc"
#include "material_converter_dialog.inc"
#include "material_converter_import.inc"
class Command final : public CommandData
{
 Dialog _dialog; // Same persistent ownership/restore pattern as Preview and Feedback.
public:
 Bool Execute(BaseDocument *,GeDialog *) override
 {
  if(!GeIsMainThreadAndNoDrawThread())return false;
  return _dialog.Open(DLG_TYPE::ASYNC,kCinecyclesConvertMaterialCommandId,-1,-1,520,420);
 }
 Bool RestoreLayout(void *secret) override
 {
  return _dialog.RestoreLayout(kCinecyclesConvertMaterialCommandId,0,secret);
 }
 Int32 GetState(BaseDocument *,GeDialog *) override {return CMD_ENABLED;}
};
}
