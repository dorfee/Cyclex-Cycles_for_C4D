// SPDX-License-Identifier: GPL-3.0-or-later
// Import Asset and Convert: loads the assets selected in the Asset Browser exactly like its own
// load action (double click), then runs the Scene Converter on the materials that load added.
// Included inside namespace convert after Convert(); reuses Options/Convert and the SDK loader.
class ImportAssetCommand final : public CommandData
{
public:
 Bool Execute(BaseDocument *,GeDialog *) override
 {
  if(!GeIsMainThreadAndNoDrawThread())return false;
  String status;
  iferr(Run(status))
  {
   status=String("Cyclex: import failed: ")+String(err.ToString());
   Feedback(FeedbackLevel::Error,"converter.import"_s,status);
  }
  StatusSetText(status);
  return true;
 }
 Int32 GetState(BaseDocument *,GeDialog *) override {return CMD_ENABLED;}
private:
 static maxon::Result<void> Run(String& status)
 {
  iferr_scope;
  const maxon::BaseArray<maxon::AssetDescription> assets=maxon::AssetManagerInterface::GetSelectedAssets() iferr_return;
  if(assets.IsEmpty()){status="Cyclex: select one or more assets in the Asset Browser first."_s;return maxon::OK;}
  const maxon::AssetRepositoryRef& repository=maxon::AssetInterface::GetUserPrefsRepository();
  if(!repository)return maxon::UnexpectedError(MAXON_SOURCE_LOCATION,"The asset repository is unavailable."_s);
  // Download first with Cinema's own progress dialog, so the load below does not race a download.
  const Bool ready=maxon::AssetManagerInterface::CheckDownloadAssetsWithModalProgressDialog(assets,repository) iferr_return;
  if(!ready){status="Cyclex: asset download cancelled; nothing was imported."_s;return maxon::OK;}

  // Materials present before the load; whatever is new afterwards came from the assets.
  BaseDocument *before=GetActiveDocument();
  maxon::HashSet<const BaseMaterial*> known;
  if(before)for(BaseMaterial *m=before->GetFirstMaterial();m;m=m->GetNext())known.Insert(m) iferr_return;

  maxon::HashMap<maxon::Id,maxon::String> load;
  for(const maxon::AssetDescription& asset:assets)load.Insert(asset.GetId(),maxon::String()) iferr_return;
  const Bool loaded=maxon::AssetManagerInterface::LoadAssets(repository,load,maxon::GetZeroRef<maxon::GraphModelPresenterRef>(),
   maxon::GetZeroRef<maxon::nodes::NodesGraphModelRef>(),maxon::String("Cyclex"_s)) iferr_return;
  BaseDocument *doc=GetActiveDocument();
  if(!loaded || !doc){status="Cyclex: Cinema 4D did not load the selected assets."_s;return maxon::OK;}
  // A scene asset may open as its own document: then every material in it is new.
  if(doc!=before)known.Reset();

  Int32 fresh=0;
  for(BaseMaterial *m=doc->GetFirstMaterial();m;m=m->GetNext())
   if(!known.Contains(m)){doc->SetActiveMaterial(m,fresh==0?SELECTION_NEW:SELECTION_ADD);++fresh;}
  if(fresh==0)
  {
   status=String("Cyclex: imported ")+String::IntToString(Int32(assets.GetCount()))+String(" asset(s); no new materials to convert.");
   EventAdd();return maxon::OK;
  }

  // Scene Converter defaults, limited to the imported materials. The import leaves the render
  // settings and the existing lights/cameras alone; displacement tags still follow the materials.
  Options options;
  options.all=false;
  options.switchRenderer=false;options.copyRenderSettings=false;
  options.lightTags=false;options.cameraTags=false;options.objectTags=false;
  String report;ConversionReport result;
  Convert(doc,options,true,report,result) iferr_return;
  GePrint(report);
  FeedbackContext feedback;feedback.document=doc->GetDocumentName().GetString();
  Feedback(FeedbackLevel::Info,"converter.import"_s,report,feedback);
  String summary=result.summary;Int32 lineEnd=0;
  if(summary.FindFirst("\n"_s,&lineEnd))summary=summary.SubStr(0,lineEnd);
  status=String("Cyclex: imported ")+String::IntToString(Int32(assets.GetCount()))+String(" asset(s), ")+
   String::IntToString(fresh)+String(" new material(s); ")+summary+String(". Report in Console.");
  EventAdd();
  return maxon::OK;
 }
};
