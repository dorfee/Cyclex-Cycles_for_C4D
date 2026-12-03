// SPDX-License-Identifier: GPL-3.0-or-later
// Same neutral Plan as the converter; no temporary C4D graphs at runtime.
namespace convert
{
static Float Luminance(const Vector& v) { return v.x*.2126+v.y*.7152+v.z*.0722; }
struct Portable
{
 struct ImageIdentity { UInt32 node=0;maxon::Url source; };
 Plan& plan;GraphCapture graph;
 maxon::BaseArray<ImageIdentity> imageSources;
 maxon::BaseArray<GraphCapture::Spec> expressionOutputs;
 explicit Portable(Plan& p,MaterialGraphData& out):plan(p),graph(out) {}
 maxon::Result<GraphCapture::Spec> Image(const Field& f)
 {
  iferr_scope;
  plan.diagnosticPath=f.path.IsPopulated()?f.path:(plan.source->GetName()+String(" / ")+String(f.port));plan.diagnosticLayer=f.layer;plan.diagnosticParameter=f.parameter;
  String file;Bool rejected=false;
  Bool ready=false;
  iferr(ready=ResolveImagePath(f.image,graph.document,graph.paths,file,&rejected))
  {
   if(err.IsInstanceOf<maxon::OutOfMemoryError>() || !rejected || !err.IsInstanceOf<maxon::IllegalArgumentError>() || err.IsInstanceOf<maxon::NullptrError>())return err;
   plan.failedImages.Append(f.image) iferr_return;
   Issue(plan,String("Image input uses constant fallback: ")+String(f.image.GetUrl())+String(" | ")+String(err.ToString()));return GraphCapture::Spec{};
  }
  if(!ready) {graph.result.pendingImages=true;return GraphCapture::Spec{};}
  if(file.IsEmpty()) return GraphCapture::Spec{};
  if(!GeFExist(Filename(file)))
  {
   plan.failedImages.Append(f.image) iferr_return;
   Issue(plan,String("Missing image input uses its constant fallback: ")+file);return GraphCapture::Spec{};
  }
  const UInt32 id=graph.AddNode(delta::material::ImageTexture) iferr_return;
  auto& identity=imageSources.Append() iferr_return;identity.node=id;identity.source=SourceImageReference(plan,f.image);
  auto& image=graph.result.images.Append() iferr_return;image.id=id;image.filename=file;
  image.colorspace=f.colorspace=="non_color"_s?2:(f.colorspace=="srgb"_s?1:(f.colorspace=="linear_srgb"_s?3:(f.colorspace=="acescg"_s?4:(f.data?2:0))));
  image.interpolation=f.interpolation==String("closest")?0:(f.interpolation==String("cubic")?2:(f.interpolation==String("smart")?3:1));
  image.extension=f.extension==String("clip")?2:(f.extension==String("extend")?1:(f.extension==String("mirror")?3:0));
  image.alpha=f.data?3:0;
  const UInt32 uv=graph.Coordinates(maxon::GraphNode()) iferr_return;
  UInt32 coordinates=uv;
  // Coordinates() already contains the sole C4D->Cycles image V conversion.
  // User texture transform belongs before that conversion (as in UV Context).
  if(f.uvScale!=Vector(1) || f.uvOffset!=Vector(0))
  {
   const UInt32 map=graph.AddNode(delta::material::Mapping) iferr_return;
   graph.VectorValue(map,1,Vector(f.uvOffset.x,1-f.uvScale.y-f.uvOffset.y,0)) iferr_return;
   graph.VectorValue(map,2,Vector(0)) iferr_return;graph.VectorValue(map,3,f.uvScale) iferr_return;
   graph.LinkTo(coordinates,0,map,4) iferr_return;coordinates=map;
  }
  graph.LinkTo(coordinates,0,id,6) iferr_return;
  if(f.channel==String("A")) return GraphCapture::Spec{id,1};
  if(f.channel==String("R") || f.channel==String("G") || f.channel==String("B"))
  {
   const UInt32 split=graph.AddNode(delta::material::RgbSplit) iferr_return;graph.LinkTo(id,0,split,1) iferr_return;
   return GraphCapture::Spec{split,f.channel==String("R")?0u:(f.channel==String("G")?1u:2u)};
  }
  if(f.data && !f.normal)
  { const UInt32 scalar=graph.AddNode(delta::material::RgbToBw) iferr_return;graph.LinkTo(id,0,scalar,1) iferr_return;return GraphCapture::Spec{scalar,0}; }
  return GraphCapture::Spec{id,0};
 }
 maxon::Result<GraphCapture::Spec> Expr(Int index,UInt32 depth=0)
 {
  iferr_scope;
  if(index<0) return GraphCapture::Spec{};
  if(depth>=32 || index>=plan.expressions.GetCount()) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Invalid portable expression."));
  if(expressionOutputs.IsEmpty()){expressionOutputs.Resize(plan.expressions.GetCount()) iferr_return;}
  if(expressionOutputs[index].id)return expressionOutputs[index];
  const auto translate=[&]()->maxon::Result<GraphCapture::Spec>
  {
  iferr_scope;
  const auto& e=plan.expressions[index];
  if(e.kind==1) return Image(e.image);
  if(e.kind==3)
  { const UInt32 id=graph.AddNode(delta::material::Color) iferr_return;graph.VectorValue(id,1,e.value,delta::material::Color3) iferr_return;return GraphCapture::Spec{id,0}; }
  if(e.kind==10)
  {
   UInt32 positionMap=0,normalMap=0;
   return graph.TriplanarCore(e.tri.blend,e.tri.curve,e.tri.unit,e.tri.scale,e.tri.offset,e.tri.rotation,UInt32(e.tri.space),nullptr,true,positionMap,normalMap,
    [&](UInt32 axis)->maxon::Result<GraphCapture::Spec>
    {
     iferr_scope;
     const Int child=(e.tri.same || axis==0)?e.a:(axis==1?e.b:e.mask);
     if(child<0)
     {const UInt32 id=graph.AddNode(delta::material::Color) iferr_return;graph.VectorValue(id,1,Vector(.8),delta::material::Color3) iferr_return;return GraphCapture::Spec{id,0};}
     // Every axis samples with its own coordinates: build the input without the shared cache.
     maxon::BaseArray<GraphCapture::Spec> saved;saved.CopyFrom(expressionOutputs) iferr_return;
     for(auto& output:expressionOutputs)output=GraphCapture::Spec{};
     const auto color=Expr(child,depth+1) iferr_return;
     expressionOutputs.CopyFrom(saved) iferr_return;
     return color;
    });
  }
  const auto a=Expr(e.a,depth+1) iferr_return;
  if(graph.result.pendingImages || !a.id) return GraphCapture::Spec{};
  if(e.kind==4)
  {
   const UInt32 id=graph.AddNode(delta::material::ColorAdjust) iferr_return;
   graph.VectorValue(id,1,Vector(0),delta::material::Color3) iferr_return;
   graph.VectorValue(id,2,e.multiplier*e.factor,delta::material::Color3) iferr_return;
   graph.VectorValue(id,3,e.value,delta::material::Color3) iferr_return;
   graph.LinkTo(a.id,a.type,id,1) iferr_return;return GraphCapture::Spec{id,0};
  }
  if(e.kind==6 || e.kind==8)
  {
   const auto b=Expr(e.b,depth+1) iferr_return;if(graph.result.pendingImages || !b.id)return GraphCapture::Spec{};
   const UInt32 id=graph.AddNode(delta::material::ColorAdjust) iferr_return;
   graph.VectorValue(id,1,Vector(0),delta::material::Color3) iferr_return;graph.VectorValue(id,2,Vector(1),delta::material::Color3) iferr_return;graph.VectorValue(id,3,Vector(0),delta::material::Color3) iferr_return;
   graph.LinkTo(a.id,a.type,id,1) iferr_return;graph.LinkTo(b.id,b.type,id,e.kind==8?3:2) iferr_return;return GraphCapture::Spec{id,0};
  }
  const auto b=Expr(e.b,depth+1) iferr_return;
  if(graph.result.pendingImages) return GraphCapture::Spec{};
  if(!b.id)return a;
  const UInt32 id=graph.AddNode(delta::material::MixColor) iferr_return;
  graph.Scalar(id,1,e.factor) iferr_return;
  graph.VectorValue(id,2,Vector(0),delta::material::Color3) iferr_return;graph.VectorValue(id,3,Vector(0),delta::material::Color3) iferr_return;
  graph.LinkTo(a.id,a.type,id,2) iferr_return;graph.LinkTo(b.id,b.type,id,3) iferr_return;
  if(e.mask>=0)
  {
   const auto mask=Expr(e.mask,depth+1) iferr_return;
   if(graph.result.pendingImages) return GraphCapture::Spec{};
   if(mask.id)
   {
    const UInt32 multiply=graph.AddNode(delta::material::MaskMultiply) iferr_return;
    graph.Scalar(multiply,1,1) iferr_return;graph.Scalar(multiply,2,e.factor) iferr_return;
    graph.LinkTo(mask.id,mask.type,multiply,1) iferr_return;graph.LinkTo(multiply,0,id,1) iferr_return;
   }
  }
  return GraphCapture::Spec{id,0};
  };
  const auto output=translate() iferr_return;
  if(output.id && !graph.result.pendingImages)expressionOutputs[index]=output;
  return output;
 }
 maxon::Result<GraphCapture::Spec> FieldSource(const Field& f)
 {
  iferr_scope;
  GraphCapture::Spec source;
  if(f.expression>=0) {source=Expr(f.expression) iferr_return;}
  else { if(f.image.IsPopulated()) {source=Image(f) iferr_return;} }
  if(!source.id || graph.result.pendingImages) return source;
  if(f.multiplier!=Vector(1) || f.offset!=Vector(0))
  {
   const UInt32 id=graph.AddNode(delta::material::ColorAdjust) iferr_return;
   graph.VectorValue(id,1,f.value,delta::material::Color3) iferr_return;
   graph.VectorValue(id,2,f.multiplier,delta::material::Color3) iferr_return;graph.VectorValue(id,3,f.offset,delta::material::Color3) iferr_return;
   graph.LinkTo(source.id,source.type,id,1) iferr_return;source={id,0};
  }
  return source;
 }
 maxon::Result<void> Capture()
 {
  iferr_scope;
  const UInt32 surface=graph.AddNode(delta::material::Principled) iferr_return;
  // Complete parameters, even when linked. Prevent stale partial socket deltas.
  for(UInt32 socket=1;socket<=17;++socket)
  {
   UChar value[28];delta::material::ExtendedDefault(socket,value,0);
   if(socket<10)
   {
    if(socket==1) { graph.VectorValue(surface,socket,Vector(.8),delta::material::Color3) iferr_return; }
    else { if(socket==2) { graph.VectorValue(surface,socket,Vector(0),delta::material::Color3) iferr_return; }
    else { graph.Scalar(surface,socket,socket==5?1.5:(socket==3||socket==6?.5:(socket==8?1:0))) iferr_return; } }
   }
   else { graph.Parameter(surface,socket,delta::material::ParameterType(delta::material::Principled,socket),value+16,delta::R32(value+8)==delta::material::Scalar?4:12) iferr_return; }
  }
  GraphCapture::Spec normal;UInt32 bump=0;
  for(const auto& f:plan.fields)
  {
   auto source=FieldSource(f) iferr_return;
   if(graph.result.pendingImages) return maxon::OK;
   if(f.normal)
   {
    if(!source.id || f.normalStrength<=0) continue;
    const UInt32 n=graph.AddNode(delta::material::NormalMap) iferr_return;
    graph.Scalar(n,1,f.normalStrength) iferr_return;graph.Word(n,2,0) iferr_return;graph.Text(n,3,String("")) iferr_return;
    graph.Word(n,4,f.normalConvention==String("directx")?1:0) iferr_return;
    graph.VectorValue(n,5,Vector(.5,.5,1),delta::material::Color3) iferr_return;
    graph.LinkTo(source.id,source.type,n,5) iferr_return;normal={n,0};continue;
   }
   if(f.bump)
   {
    if(!source.id) continue;
    bump=graph.AddNode(delta::material::Bump) iferr_return;
    graph.Scalar(bump,1,f.normalStrength) iferr_return;graph.Scalar(bump,2,.1) iferr_return;graph.Word(bump,3,f.bumpInvert?1:0) iferr_return;
    graph.Scalar(bump,4,0) iferr_return;graph.Scalar(bump,5,.1) iferr_return;graph.LinkTo(source.id,source.type,bump,4) iferr_return;continue;
   }
   UInt32 socket=0;for(UInt32 i=0;i<17;++i) if(String(f.port)==String(kPrincipledInputs[i])) {socket=i+1;break;}
   if(!socket || socket==10) continue;
   if(f.color) { graph.VectorValue(surface,socket,f.value,delta::material::Color3) iferr_return; }
   else { graph.Scalar(surface,socket,Luminance(f.value)) iferr_return; }
   if(source.id) { graph.LinkTo(source.id,source.type,surface,socket) iferr_return; }
  }
  if(bump) {if(normal.id){ graph.LinkTo(normal.id,0,bump,6) iferr_return; }normal={bump,0};}
  if(normal.id){ graph.LinkTo(normal.id,0,surface,10) iferr_return; }
  UInt32 displacementOutput=0;
  if(plan.displacement>=0)
  {
   namespace m=delta::material;
   const auto height=Expr(plan.displacement) iferr_return;
   if(graph.result.pendingImages) return maxon::OK;
   if(height.id)
   {
    const UInt32 node=graph.AddNode(m::Displacement) iferr_return;
    graph.Scalar(node,1,0) iferr_return;graph.Scalar(node,2,plan.displacementMidlevel) iferr_return;
    graph.Scalar(node,3,plan.displacementScale*GraphCapture::kDisplacementUnit) iferr_return;
    graph.VectorValue(node,4,Vector(0)) iferr_return;graph.Word(node,5,0) iferr_return;
    graph.LinkTo(height.id,height.type,node,1) iferr_return;
    displacementOutput=graph.AddNode(m::DisplacementOutput) iferr_return;
    graph.VectorValue(displacementOutput,1,Vector(0)) iferr_return;graph.Word(displacementOutput,2,2) iferr_return; // Both
    graph.LinkTo(node,0,displacementOutput,1) iferr_return;
   }
  }
  return graph.Finish(surface,displacementOutput);
 }
};
}
maxon::Result<Bool> ReadForeignMaterialGraph(BaseMaterial *source,BaseDocument *doc,MaterialGraphData& result,String& error,maxon::BaseArray<MaterialImagePath>*paths,UInt64 materialId,UInt64 epoch,Bool silent)
{
 iferr_scope_handler {error=String(err.ToString());return err;};
 if(!GeIsMainThreadAndNoDrawThread()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,String("Material reader is forbidden during Draw."));
 if(!source) return false;
 convert::Plan p;p.source=source;
 maxon::BaseArray<AssetEntry> inventory;convert::CollectSourceImages(p,inventory) iferr_return;
 iferr(convert::ReadMaterial(p))
 {
  if(err.IsInstanceOf<maxon::OutOfMemoryError>()) return err;
  if(!err.IsInstanceOf<maxon::IllegalArgumentError>() && !err.IsInstanceOf<maxon::IllegalStateError>()) return err;
  p.fields.Reset();p.expressions.Reset();p.retainedBranches.Reset();p.displacement=-1;convert::DefaultFields(p) iferr_return;p.supported=true;
  convert::Issue(p,String("Source reader approximation: ")+String(err.ToString()));
 }
 if(!p.supported) return false;
 convert::Portable capture(p,result);capture.graph.document=doc;capture.graph.paths=paths;
 capture.Capture() iferr_return;
 if(p.diagnosticFailure)return p.diagnosticFailure;
 if(silent)return true;
 FeedbackContext context;context.document=doc?doc->GetDocumentName().GetString():String();context.entity=materialId;context.epoch=epoch;context.path=source->GetName();
 FeedbackBeginSnapshot(context);
 for(const auto& notice:p.notices)
 {
  context.path=notice.path.IsPopulated()?notice.path:source->GetName();context.layer=notice.layer;context.parameter=notice.parameter;
  Feedback(notice.warning?FeedbackLevel::Warning:FeedbackLevel::Info,String("material.reader.")+String::IntToString(Int64(notice.text.GetHashCode())),notice.text,context);
 }
 context.path=source->GetName();context.layer=context.parameter=0;
 // Identify only reachable expression images. Discarded Fusion branches stay inventory-only.
 Bool usedExpressions[256]{};
 for(const auto& field:p.fields)if(field.expression>=0 && field.expression<256)usedExpressions[field.expression]=true;
 if(p.displacement>=0 && p.displacement<256)usedExpressions[p.displacement]=true;
 for(Int pass=0;pass<p.expressions.GetCount();++pass)
  for(Int i=0;i<p.expressions.GetCount();++i)if(usedExpressions[i])
   for(Int child:{p.expressions[i].a,p.expressions[i].b,p.expressions[i].mask})if(child>=0 && child<256)usedExpressions[child]=true;
 // Canonical authoring identities survive asset->cache resolution. Only images
 // retained by Finish are marked connected; dropped branches stay inventory-only.
 maxon::BaseArray<maxon::Url> usedImages,missingImages;
 if(result.pendingImages)
 {
  for(const auto& f:p.fields) if(f.expression<0 && f.image.IsPopulated()) {usedImages.Append(convert::SourceImageReference(p,f.image)) iferr_return;}
  for(Int i=0;i<p.expressions.GetCount();++i) if(usedExpressions[i] && p.expressions[i].kind==1)
   {usedImages.Append(convert::SourceImageReference(p,p.expressions[i].image.image)) iferr_return;}
 }
 else
 {
  for(const auto& identity:capture.imageSources)
   for(const auto& retained:result.images) if(identity.node==retained.id)
    {usedImages.Append(identity.source) iferr_return;break;}
 }
 for(const auto& failed:p.failedImages) {missingImages.Append(convert::SourceImageReference(p,failed)) iferr_return;}
 // Inventory is reference-only. Never call ResolveImagePath on loose images.
 for(const auto& image:p.sourceImages)
 {
  Bool used=false;
  for(const auto& reference:usedImages) if(reference==image.url) {used=true;break;}
  String status=used?(result.pendingImages?String("loading"):String("connected")):String("unused");
  for(const auto& failed:missingImages)if(failed==image.url)status=String("missing");
  if(image.url.GetScheme()==maxon::URLSCHEME_FILESYSTEM && !GeFExist(cinema::MaxonConvert(image.url))) status=String("missing");
  context.path=source->GetName()+String(" / ")+image.label;
  Feedback(status==String("missing")?FeedbackLevel::Warning:FeedbackLevel::Info,String("material.image"),status+String(" ")+String(image.url.GetUrl()),context);
 }
 FeedbackEndSnapshot(context);
 return true;
}
