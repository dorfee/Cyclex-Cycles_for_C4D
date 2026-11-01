// SPDX-License-Identifier: GPL-3.0-or-later
// User-triggered conversion only. SDK owns export, graph transactions and Undo.
#include "material_converter_exchange.inc"
#include "material_reader_graph.inc"
namespace convert
{
#include "material_converter_texture_set.inc"
template<typename T> maxon::Result<void> Set(const maxon::GraphNode& node, const char *name, const T& value)
{
 iferr_scope;
 const auto input=node.GetInputs().FindChild(maxon::Id(name)) iferr_return;
 if (!input.IsValid()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Converter target port missing."_s);
 input.SetPortValue(value) iferr_return;
 return maxon::OK;
}
maxon::Result<void> Option(const maxon::GraphNode& node, const char *name, const char *value)
{
 iferr_scope;
 const auto id=maxon::InternedId::Create(value) iferr_return;
 Set(node,name,id) iferr_return;
 return maxon::OK;
}
Bool Cancelled()
{
 auto *thread=GeGetEscTestThread();
 return thread && thread->TestBreak();
}
maxon::Result<void> Connect(const maxon::GraphNode& from, const maxon::GraphNode& node, const char *name)
{
 iferr_scope;
 const auto input=node.GetInputs().FindChild(maxon::Id(name)) iferr_return;
 if (!from.IsValid() || !input.IsValid()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Converter target wire missing."_s);
 from.Connect(input) iferr_return;
 return maxon::OK;
}
maxon::Result<maxon::GraphNode> Add(const maxon::nodes::NodesGraphModelRef& graph, const char *asset, const char *label)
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
maxon::Result<maxon::GraphNode> Image(const maxon::nodes::NodesGraphModelRef& graph, const Field& field, maxon::BaseArray<ImageCache>& cache)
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
 Option(image,"interpolation",field.interpolation=="closest"_s?"closest":"linear") iferr_return;
 const char *space=color=="non_color"_s?"non_color":(color=="srgb"_s?"srgb":"auto");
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
maxon::Result<void> Fill(BaseMaterial *material, const Plan& plan, Bool standard)
{
 iferr_scope;
 auto *owner=static_cast<NodeMaterial *>(material);
 if (owner->HasSpace(kSpace)) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"An existing Cinecycles graph is never overwritten."_s);
 Bool created=false,complete=false;
 finally
 {
  if (created && !complete)
  {
   iferr (owner->RemoveGraph(kSpace)) GePrint(String("Cinecycles converter cleanup: ")+String(err.ToString()));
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
   Field loose;loose.port="Unconnected source image";loose.image=source.url;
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
String ResultName(Action action)
{
 switch(action)
 {
  case Action::AddSpace:return "«Cyclex» graph inside source"_s;
  case Action::CopyOnly:return "«Cyclex» copies only, no reassign"_s;
  case Action::CopyAndAssign:return "«Cyclex» copies + reassign Material Tags"_s;
 }
 return "Invalid result"_s;
}
struct Options { Bool standard=true,all=false,strict=false,textureNames=false,applyGuessed=false,rereadSource=false;Action action=Action::CopyAndAssign; };
struct Assignment { TextureTag *tag=nullptr;BaseMaterial *oldMaterial=nullptr,*replacement=nullptr; };
Bool AppliesShading(const Plan& plan) {return !plan.imagesOnly || (plan.textureSet && plan.applyTextureSet); }
maxon::Result<void> GatherTags(BaseObject *object, const maxon::BaseArray<Plan>& plans, maxon::BaseArray<Assignment>& tags, UInt32 depth=0)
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
maxon::Result<void> Convert(BaseDocument *doc, const Options& options, Bool apply, String& report)
{
 iferr_scope;
 if (!doc || !GeIsMainThreadAndNoDrawThread()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Conversion requires the main thread outside drawing."_s);
 if (!g_spaceReady) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Cinecycles node space is not ready."_s);
 StopAllThreads();
 maxon::BaseArray<Plan> plans;Int skipped=0;
 finally {for (auto& plan:plans) if (plan.prepared && !plan.prepared->GetDocument()) BaseMaterial::Free(plan.prepared);StatusClear();};
 AutoAlloc<AtomArray> selected;
 if (!selected) return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 doc->GetActiveMaterials(*selected);
 report="Cinecycles Material Converter\nSurface values + image references; native classic slots are audited after SDK export.\nRequests image references only; pixel baking is not implemented here. Volume/Displacement/AOVs and animation are not transferred; Take/XRef overrides are not rewritten.\n"_s;
 report+=String("Options: target=")+String(options.standard?"Cycles C":"Cycles B")+
  String(" scope=")+String(options.all?"all":"selected")+String(" publication=")+ResultName(options.action)+
  String(" strict=")+String::IntToString(options.strict?1:0)+String(" filename_guess=")+String::IntToString(options.textureNames?1:0)+
  String(" apply_guessed=")+String::IntToString(options.applyGuessed?1:0)+String(" reread_source=")+String::IntToString(options.rereadSource?1:0)+String("\n");
 if (!options.all && !selected->GetCount()) {report+="Select materials in Material Manager or choose All materials.\n"_s;return maxon::OK;}
 maxon::BaseArray<AssetEntry> sourceAssets;
 Filename lastAssetPath;
 const auto assetResult=GetAllAssets(doc,false,sourceAssets,lastAssetPath,
  ASSETDATA_FLAG::TEXTURESONLY|ASSETDATA_FLAG::NOSUBSTANCES|ASSETDATA_FLAG::MULTIPLEUSE|
  ASSETDATA_FLAG::DONOTRESOLVE|ASSETDATA_FLAG::CURRENTTAKEONLY);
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
   {++skipped;report+=String("[SKIP] ")+material->GetName()+String(": existing Cinecycles graph preserved. To recover wires, enable retained-source reconversion with a Copies result mode.\n");continue;}
   const auto spaces=material->GetAllNimbusRefs() iferr_return;Bool retained=false;
   for(const auto& space:spaces)if(space.GetKey()!=kSpace)retained=true;
   if(!retained)
   {++skipped;report+=String("[SKIP] ")+material->GetName()+String(": no retained foreign source graph; use the original/source backup material.\n");continue;}
  }
  if (Cancelled()) {report+="Cancelled before publication; scene unchanged.\n"_s;return maxon::OK;}
  auto& plan=plans.Append() iferr_return;plan.source=material;
  StatusSetText(String("Cinecycles: ")+material->GetName());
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
  const Bool strictFallback=options.strict && plan.supported && plan.issues;
  if ((!plan.supported || strictFallback) && plan.sourceImages.IsPopulated()) ImagesOnly(plan);
  if (strictFallback)
   plan.details+="  [STRICT FALLBACK] Supported inputs discarded by the selected strict policy. Disable strict mode to retain the shared reader's partial PBR result.\n"_s;
  if (options.textureNames) { ConnectTextureSet(plan) iferr_return; }
  plan.applyTextureSet=plan.textureSet && options.applyGuessed;
  if(plan.textureSet)plan.details+=plan.applyTextureSet?
   String("  [PUBLICATION] Guessed PBR follows the selected Result mode; source node graphs are retained; in-source Undo restores the pre-conversion material.\n"):
   String("  [PUBLICATION] Guessed PBR copy will remain unassigned (Apply guessed PBR is off).\n");
  for (const auto& image:plan.sourceImages)
   plan.details+=String("  [SOURCE IMAGE] ")+image.label+String(" <- ")+String(image.url.GetUrl())+String("\n");
  report+=String(plan.textureSet?"[TEXTURE SET APPROXIMATION] ":(plan.imagesOnly?"[IMAGES ONLY] ":(plan.supported && (!options.strict || !plan.issues)?"[READY] ":"[SKIP] ")))+material->GetName()+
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
  plan.prepared->SetLayerObject(plan.source->GetLayerObject(doc));
  plan.prepared->SetName(plan.source->GetName()+(options.standard?String(" [Cycles C]"):String(" [Cycles B]"))+(plan.textureSet?String(" [texture set]"):(plan.imagesOnly?String(" [images only]"):String())));
 }
 if (!apply || !ready)
 {report+=String("Ready: ")+String::IntToString(ready)+String("; skipped: ")+String::IntToString(skipped)+String("; scene unchanged.\n");return maxon::OK;}
 maxon::BaseArray<Assignment> tags;
 if (options.action==Action::CopyAndAssign) { GatherTags(doc->GetFirstObject(),plans,tags) iferr_return; }
 if (Cancelled()) {report+="Cancelled before publication; scene unchanged.\n"_s;return maxon::OK;}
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
  return maxon::OK;
 };
 iferr (publish())
 {
  doc->EndUndo();undoOpen=false;
  const Bool restored=!undoCount || doc->DoUndo();
  // Undo may have freed inserted copies. Detached, not-yet-inserted copies
  // remain owned by the outer finally and must still be freed there.
  for (auto& plan:plans) if (plan.inserted) {plan.prepared=nullptr;plan.inserted=false;}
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
 report+=String("Outcomes: edited originals=")+String::IntToString(edited)+String("; assigned copies=")+String::IntToString(assigned)+
  String("; unassigned copies=")+String::IntToString(unassigned)+String("; applied guessed PBR=")+String::IntToString(guessedApplied)+
  String("; images-only copies=")+String::IntToString(imagesOnly)+String("; skipped=")+String::IntToString(skipped)+String("\n");
 report+=String("Converted: ")+String::IntToString(ready)+String("; reassigned Material Tags: ")+String::IntToString(tags.GetCount())+
  String(options.action==Action::AddSpace?". Source cards and Material Tags retained; Undo restores pre-conversion source state.\n":". Original materials retained. Undo restores this launch.\n");
 return maxon::OK;
}
class Dialog final : public GeDialog
{
 Bool _busy=false;
 enum { Family=1000,Scope,Mode,Strict,TextureNames,Analyze,Run,Close,Report,ApplyGuessed,RereadSource,DocumentLabel };
 void RefreshOptions()
 {
  Int32 mode=Int32(Action::CopyAndAssign);Bool names=false;
  GetInt32(Mode,mode);GetBool(TextureNames,names);
  const Bool copies=mode!=Int32(Action::AddSpace);
  Enable(RereadSource,!_busy && copies);
  if(!copies)SetBool(RereadSource,false);
  Enable(ApplyGuessed,!_busy && names);
 }
 void RefreshDocument()
 {
  BaseDocument *doc=GetActiveDocument();
  SetString(DocumentLabel,doc?String("Document: ")+doc->GetDocumentName().GetString():String("No active document"));
  Enable(Analyze,!_busy && doc!=nullptr);Enable(Run,!_busy && doc!=nullptr);
 }
 void Busy(Bool value)
 {
  _busy=value;
  Enable(Family,!value);Enable(Scope,!value);Enable(Mode,!value);
  Enable(Strict,!value);Enable(TextureNames,!value);Enable(Close,!value);
  RefreshOptions();RefreshDocument();
 }
public:
 Bool CreateLayout() override
 {
  SetTitle("Cinecycles Material Converter"_s);
  AddStaticText(DocumentLabel,BFH_SCALEFIT,0,0,""_s,BORDER_NONE);
  GroupBegin(0,BFH_SCALEFIT,2,0,""_s,0);
  AddStaticText(0,BFH_LEFT|BFV_TOP,0,0,"Target"_s,BORDER_NONE);AddRadioGroup(Family,BFH_SCALEFIT,1);
  AddChild(Family,0,"Cycles C — Cinema / RS style"_s);AddChild(Family,1,"Cycles B — Cycles / Blender style"_s);
  AddStaticText(0,BFH_LEFT|BFV_TOP,0,0,"Materials"_s,BORDER_NONE);AddRadioGroup(Scope,BFH_SCALEFIT,1);
  AddChild(Scope,0,"Selected in Material Manager"_s);AddChild(Scope,1,"All materials in this document"_s);
  AddStaticText(0,BFH_LEFT|BFV_TOP,0,0,"Result"_s,BORDER_NONE);AddRadioGroup(Mode,BFH_SCALEFIT,1);
  AddChild(Mode,Int32(Action::AddSpace),ResultName(Action::AddSpace));
  AddChild(Mode,Int32(Action::CopyOnly),ResultName(Action::CopyOnly));
  AddChild(Mode,Int32(Action::CopyAndAssign),ResultName(Action::CopyAndAssign));
  GroupEnd();
  AddCheckbox(RereadSource,BFH_SCALEFIT,0,0,"Reconvert retained source into new copies; keep existing Cycles graphs"_s);
  AddCheckbox(Strict,BFH_SCALEFIT,0,0,"Skip unsupported shading; retain all images in copies"_s);
  AddCheckbox(TextureNames,BFH_SCALEFIT,0,0,"Connect unique texture filenames in fallback materials (approximate)"_s);
  AddCheckbox(ApplyGuessed,BFH_SCALEFIT,0,0,"Apply guessed PBR using Result mode (approximate)"_s);
  AddStaticText(0,BFH_SCALEFIT,0,0,"Existing Cycles graphs are preserved. In-source mode adds no cards; Undo restores the source. Images-only fallback requires copies."_s,BORDER_NONE);
  GroupBegin(0,BFH_SCALEFIT,3,0,""_s,0);
  AddButton(Analyze,BFH_SCALEFIT,0,0,"Analyze"_s);AddButton(Run,BFH_SCALEFIT,0,0,"Convert"_s);AddButton(Close,BFH_SCALEFIT,0,0,"Close"_s);
  GroupEnd();
  AddMultiLineEditText(Report,BFH_SCALEFIT|BFV_SCALEFIT,680,280,DR_MULTILINE_READONLY|DR_MULTILINE_WORDWRAP);
  return true;
 }
 Bool InitValues() override
 {
  SetInt32(Family,0);SetInt32(Scope,0);SetInt32(Mode,Int32(Action::CopyAndAssign));
  SetBool(Strict,false);SetBool(RereadSource,false);SetBool(TextureNames,false);SetBool(ApplyGuessed,false);
  SetString(Report,"Choose Target, Materials and Result. Analyze reads only. Each click uses the active document and current Material Manager selection. All collected images are retained; source-only mode skips images-only fallback.\nA conversion is one Undo operation."_s);
  Busy(false);return true;
 }
 Bool CoreMessage(Int32 id,const BaseContainer& message) override
 {
  if(id==EVMSG_CHANGE && !_busy && GeIsMainThreadAndNoDrawThread() && CheckCoreMessage(message))RefreshDocument();
  return GeDialog::CoreMessage(id,message);
 }
 Bool Command(Int32 id,const BaseContainer&) override
 {
  if(_busy)return true;
  if(id==Close){GeDialog::Close();return true;}
  if(id==TextureNames || id==Mode){RefreshOptions();return true;}
  if(id!=Analyze && id!=Run)return true;
  if(!GeIsMainThreadAndNoDrawThread())return true;
  // Do not retain document/material pointers across modeless panel events.
  BaseDocument *doc=GetActiveDocument();
  if(!doc){RefreshDocument();SetString(Report,"Open a document before conversion."_s);return true;}
  Int32 family=0,scope=0,mode=Int32(Action::CopyAndAssign);Bool strict=false,textureNames=false,applyGuessed=false,rereadSource=false;
  GetInt32(Family,family);GetInt32(Scope,scope);GetInt32(Mode,mode);GetBool(Strict,strict);GetBool(TextureNames,textureNames);GetBool(ApplyGuessed,applyGuessed);GetBool(RereadSource,rereadSource);
  Options options;
  switch(mode)
  {
   case Int32(Action::AddSpace):options.action=Action::AddSpace;break;
   case Int32(Action::CopyOnly):options.action=Action::CopyOnly;break;
   case Int32(Action::CopyAndAssign):options.action=Action::CopyAndAssign;break;
   default:SetString(Report,"Choose a valid Result."_s);return true;
  }
  options.standard=family==0;options.all=scope==1;options.strict=strict;
  options.rereadSource=rereadSource && options.action!=Action::AddSpace;
  options.textureNames=textureNames;options.applyGuessed=textureNames && applyGuessed;
  Busy(true);
  finally {Busy(false);};
  const String documentName=doc->GetDocumentName().GetString();
  String report;
  iferr (Convert(doc,options,id==Run,report))
  {report+=String("\n[ERROR] ")+String(err.ToString());Feedback(FeedbackLevel::Error,"converter.error"_s,String(err.ToString()));}
  GePrint(report);
  FeedbackContext feedback;feedback.document=documentName;
  Feedback(FeedbackLevel::Info,"converter.report"_s,report,feedback);
  SetString(Report,report.GetLength()>60000?report.SubStr(0,60000)+String("\nFull report in Console."):report);
  return true;
 }
};
class Command final : public CommandData
{
 Dialog _dialog; // Same persistent ownership/restore pattern as Preview and Feedback.
public:
 Bool Execute(BaseDocument *,GeDialog *) override
 {
  if(!GeIsMainThreadAndNoDrawThread())return false;
  return _dialog.Open(DLG_TYPE::ASYNC,kCinecyclesConvertMaterialCommandId,-1,-1,760,650);
 }
 Bool RestoreLayout(void *secret) override
 {
  return _dialog.RestoreLayout(kCinecyclesConvertMaterialCommandId,0,secret);
 }
 Int32 GetState(BaseDocument *,GeDialog *) override {return CMD_ENABLED;}
};
}
