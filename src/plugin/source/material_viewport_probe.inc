// SPDX-License-Identifier: GPL-3.0-or-later
// V1a: public RS exchange boundary only, on a detached material copy.
// Does not run a provider/job/render, add a bridge, or change active node space.
namespace viewportprobe44
{
static maxon::Result<void> Run(BaseDocument *document,FeedbackContext& context,const char *&stage)
{
  iferr_scope;
  context.document=document->GetDocumentName().GetString();
  auto *selected=document->GetActiveMaterial();
  if(!selected || !selected->IsNodeBased())
  {Feedback(FeedbackLevel::Warning,"viewport.v1a.selection"_s,"Select one node material with an RS graph; no material was created."_s,context);return maxon::OK;}
  context.path=selected->GetName();
  const maxon::Id rs("com.redshift3d.redshift4c4d.class.nodespace");
  if(!static_cast<NodeMaterial*>(selected)->HasSpace(rs))
  {Feedback(FeedbackLevel::Warning,"viewport.v1a.selection"_s,"Selected material has no RS graph; source unchanged."_s,context);return maxon::OK;}
  stage="detached copy";
  auto *sandbox=BaseDocument::Alloc();
  if(!sandbox)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  finally{BaseDocument::Free(sandbox);};
  sandbox->SetDocumentPath(document->GetDocumentPath());
  auto *copy=static_cast<BaseMaterial*>(selected->GetClone(COPYFLAGS::NONE,nullptr));
  if(!copy)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  sandbox->InsertMaterial(copy);
  Feedback(FeedbackLevel::Info,"viewport.v1a.begin"_s,
   String("plugin=")+String(CINECYCLES_BUILD_ID)+String(" | detached material copy; public Initialize/parameters/configure only; no provider execution or viewport attachment."),context);
  {
   // Destruction order matters: request/parameters/exchange/graph references
   // leave this scope before the detached document and copied owner are freed.
   auto *owner=static_cast<NodeMaterial*>(copy);
   const auto graph=owner->GetGraph(rs) iferr_return;
   maxon::NodePath end,solo;
   owner->GetMaterialNodePath(rs,end) iferr_return;owner->GetSoloNodePath(rs,solo) iferr_return;
   if(end.IsEmpty())return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Copied RS material has no end path."_s);
   const auto dictionary=maxon::nodes::NodeSpaceHelpersInterface::GetNodeSpaceData(rs);
   const auto factory=dictionary.Get(maxon::nodes::NODESPACE::MATERIALEXCHANGECLASS,maxon::Class<maxon::nodes::MaterialExchangeRef>());
   if(!factory)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"RS exchange class is not publicly registered."_s);
   stage="create exchange";
   const auto exchange=factory.Create() iferr_return;
   stage="initialize exchange";
   exchange.Initialize(maxon::nodes::MATERIALEXCHANGE::INTENT_VIEWPORT.GetId(),
    maxon::NODESPACE::EXCHANGE::BUNDLE::VIEWPORTMATERIAL::GetId(),graph,end,solo) iferr_return;
   stage="material parameters";
   const auto parameters=exchange.GetMaterialParameters() iferr_return;
   maxon::BaseArray<maxon::Id> textureIds;
   String result=String("exchange=")+String(factory.GetId().ToString())+String(" end=")+String(end.ToString())+String(" solo=")+String(solo.ToString());
   Int shown=0;
   for(const auto& entry:parameters)
   {
    if(entry.GetValue().GetType()!=maxon::GetDataType<maxon::nodes::PackedMaterialParameter>())continue;
    const auto& value=entry.GetValue().Get<maxon::nodes::PackedMaterialParameter>() iferr_return;
    const auto key=entry.GetKey().Get<maxon::InternedId>() iferr_return;
    if(!value._isConstant){textureIds.Append(maxon::Id(key)) iferr_return;}
    if(shown++<64)result+=String("\n")+String(key.ToString())+String(value._isConstant?" constant=":" textured; fallback=")+String(value._value.ToString()).SubStr(0,160);
   }
   Feedback(FeedbackLevel::Info,"viewport.v1a.parameters"_s,result,context);
   stage="configure provider request";
   const auto request=maxon::DataDictionaryObjectClass().Create() iferr_return;
   const auto intent=maxon::InternedId::Create("net.maxon.nodes.previewimagerequest.intent_materialexchange") iferr_return;
   request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::INTENT,intent) iferr_return;
   request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,graph.GetNode(solo.IsPopulated()?solo:end)) iferr_return;
   request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTURESIZE,maxon::IntVector2d(64,64)) iferr_return;
   request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROGRESSIONTHRESHOLD,maxon::UInt32(0)) iferr_return;
   request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTUREIDS,static_cast<maxon::BaseArray<maxon::Id>&&>(textureIds)) iferr_return;
   exchange.ConfigureTextureProviderRequest(request) iferr_return;
   const auto provider=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER,maxon::Class<maxon::nodes::PreviewImageProviderRef>());
   Feedback(provider?FeedbackLevel::Info:FeedbackLevel::Warning,"viewport.v1a.provider"_s,
    String("configured provider=")+(provider?String(provider.GetId().ToString()):String("null"))+
    String(" | factory observed only; provider NOT instantiated, no textures computed."),context);
  }
  Feedback(FeedbackLevel::Info,"viewport.v1a.complete"_s,
   "Boundary probe completed. This does not prove pixels, viewport attachment, updates, cancellation, performance or bridge necessity."_s,context);
  return maxon::OK;
}
class Command final : public CommandData
{
public:
 Bool Execute(BaseDocument *document,GeDialog*) override
 {
  if(!document || !GeIsMainThreadAndNoDrawThread())return false;
  const char *stage="selection";FeedbackContext context;
  iferr(Run(document,context,stage))
  {
   Feedback(FeedbackLevel::Warning,"viewport.v1a.error"_s,
    String("stage=")+String(stage)+String(" | ")+String(err.ToString()),context);
  }
  return true;
 }
};
}
Bool RegisterViewportProbe()
{
 return RegisterCommandPlugin(kCinecyclesViewportProbeCommandId,"RS Viewport Probe V1a"_s,
  PLUGINFLAG_HIDEPLUGINMENU,nullptr,"Probe one copied RS material through the public exchange API without rendering"_s,
  NewObjClear(viewportprobe44::Command));
}
