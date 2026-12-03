// SPDX-License-Identifier: GPL-3.0-or-later
// Native, modeless GeDialog. Owned report strings only; no document pointers
// survive a Command call. Cinema owns focus, scrolling, theme and docking.
class Dialog final : public GeDialog
{
 Bool _busy=false,_advanced=false,_reportValid=false,_reportOpen=false;
 String _lastSummary;
 SimpleListView _audit;
 enum { Family=1000,Scope,Mode,Strict,TextureNames,Analyze,Run,Close,Report,ApplyGuessed,RereadSource,DocumentLabel,LightTags,CameraTags,SwitchRenderer,
  ColorPolicy,ResultNote,ColorNote,AdvancedToggle,AdvancedBody,FormScroll,ReportTabs,Summary,Audit,AuditNote,LiveStatus,ObjectTags,RenderMode,ReportToggle,ReportBody,DisplacementTags };
 enum { ColMaterial=1,ColTexture,ColSource,ColTarget,ColDecision };
 // A hidden/shown group must be re-laid out through its own parent (1301), then
 // the root, before redraw; LayoutChanged on the scroll group alone repaints the
 // old and new positions at once (the doubled Advanced/Report section).
 void Relayout()
 {
  LayoutChanged(1301);LayoutChanged(1300);
 }
 void Toggle(Int32 body,Int32 button,Bool open,const String& title)
 {
  HideElement(body,!open);SetString(button,(open?String("▼ "):String("▶ "))+title);Relayout();
 }
 void RefreshSummary()
 {
  Int32 family=0,scope=1,mode=Int32(Action::AddSpace),policy=Int32(TextureColorPolicy::Auto);
  Bool lights=true,cameras=true,renderer=true;
  GetInt32(Family,family);GetInt32(Scope,scope);GetInt32(Mode,mode);GetInt32(ColorPolicy,policy);
  GetBool(LightTags,lights);GetBool(CameraTags,cameras);GetBool(SwitchRenderer,renderer);
  if(family==2)
  {
   String native=String("Target: Standard Render\nMaterials: ")+String(scope?"All in this document":"Selected in Material Manager")+
    String("\nResult: ")+String(mode==0?"replace materials, remove originals":(mode==1?"new materials only, scene unchanged":"new materials assigned, originals kept"))+
    String("\nRS lights: ")+String(mode!=1 && lights?"replace with Cinema lights / Sky":"unchanged")+
    String("; RS cameras: ")+String(mode!=1 && cameras?"replace with Cinema cameras":"unchanged")+
    String("\nCyclex Object tags: ")+String(mode!=1?"visibility to Compositing tag, then removed":"unchanged")+
    String("\nRenderer: ")+String(mode!=1 && renderer?"switch to Standard on Convert":"unchanged")+String("\n");
   if(_lastSummary.IsPopulated())native+=String(_reportValid?"\nLast run:\n":"\nLast run (may be out of date; Analyze again):\n")+_lastSummary;
   SetString(Summary,native);
   return;
  }
  String text=String("Target: ")+String(family?"Cycles (Blender names)":"Cyclex")+String("\nMaterials: ")+String(scope?"All in this document":"Selected in Material Manager")+
   String("\nResult: ")+ResultName(Action(mode),family==0)+String("\nImage texture profile: ")+String(policy==Int32(TextureColorPolicy::Auto)?"Auto; data maps Non-Color":"From source node; missing -> Auto; data maps Non-Color")+
   String("\nLights: ")+String(lights?"add missing tags, Override OFF":"unchanged")+String("; Cameras: ")+String(cameras?"add missing tags, Override OFF":"unchanged")+
   String("\nRenderer: ")+String(renderer?"switch to Cyclex on Convert":"unchanged")+String("\n");
  if(_lastSummary.IsPopulated())text+=String(_reportValid?"\nLast run:\n":"\nLast run (may be out of date; Analyze again):\n")+_lastSummary;
  else text+="\nAnalyze reads the current document without publishing changes. Convert scene uses one Undo.\n"_s;
  Bool objects=false,displaced=true;Int32 renderMode=1;GetBool(ObjectTags,objects);GetBool(DisplacementTags,displaced);GetInt32(RenderMode,renderMode);
  text+=String("\nRS Object tags: ")+String(objects?"map supported overrides; retain source":"unchanged")+
   String("\nDisplacement objects: ")+String(displaced?"Cyclex Object tag with Linear subdivision":"unchanged")+
   String("\nRender Settings: ")+String(!renderer?"unchanged":(renderMode?"copy + activate":"current"));
  SetString(Summary,text);
 }
 void InvalidateReport()
 {
  _reportValid=false;
  SetString(LiveStatus,"Changed — Analyze to refresh."_s);
  SetString(AuditNote,"Last captured texture inputs; may be out of date. Analyze again to refresh."_s);
  RefreshSummary();
 }
 void RefreshOptions()
 {
  Int32 mode=Int32(Action::AddSpace),policy=0;Bool names=true;
  GetInt32(Mode,mode);GetInt32(ColorPolicy,policy);GetBool(TextureNames,names);
  const Bool copies=mode!=Int32(Action::AddSpace);
  Enable(RereadSource,!_busy && copies);if(!copies)SetBool(RereadSource,false);
  Enable(ApplyGuessed,!_busy && names);
  Int32 family=0;GetInt32(Family,family);
  const Bool native=family==2; // These options have no meaning for the Standard target.
  for(Int32 id:{ColorPolicy,TextureNames,ObjectTags,DisplacementTags})Enable(id,!_busy && !native);
  if(native){Enable(RereadSource,false);Enable(ApplyGuessed,false);}
  Bool renderer=true;GetBool(SwitchRenderer,renderer);Enable(RenderMode,!_busy && renderer);
  RefreshSummary();
 }
 void RefreshDocument()
 {
  BaseDocument *doc=GetActiveDocument();

  Enable(Analyze,!_busy && doc!=nullptr);Enable(Run,!_busy && doc!=nullptr);
 }
 void Busy(Bool value)
 {
  _busy=value;
  for(Int32 id:{Family,Scope,Mode,Strict,TextureNames,Close,LightTags,CameraTags,SwitchRenderer,ColorPolicy,AdvancedToggle,ObjectTags,DisplacementTags,ReportToggle})Enable(id,!value);
  RefreshOptions();RefreshDocument();
 }
 Bool PopulateAudit(const ConversionReport& result)
 {
  // This widget owns its cell strings. No Plan, material or graph pointer kept.
  for(Int32 i=_audit.GetItemCount()-1;i>=0;--i)
  {Int32 id=0;BaseContainer row;if(!_audit.GetItemLine(i,&id,&row) || !_audit.RemoveItem(id))return false;}
  BaseContainer header;header.SetString(ColMaterial,"Material"_s);header.SetString(ColTexture,"Texture / input"_s);
  header.SetString(ColSource,"Source node"_s);header.SetString(ColTarget,"Target input"_s);header.SetString(ColDecision,"Decision"_s);
  if(!_audit.SetItem(0,header))return false;
  Int32 id=1;
  for(const auto& row:result.textures)
  {
   BaseContainer data;data.SetString(ColMaterial,row.material);data.SetString(ColTexture,row.texture);data.SetString(ColSource,row.source);
   data.SetString(ColTarget,row.target);data.SetString(ColDecision,row.decision);
   if(!_audit.SetItem(id++,data))return false;
  }
  _audit.DataChanged();_audit.Redraw();
  SetString(AuditNote,result.omittedTextures?
   String("Showing first 2000 inputs; ")+String::IntToString(result.omittedTextures)+String(" more in Log / Console."):
   String("Captured image inputs: ")+String::IntToString(result.textures.GetCount())+String(". Input decoding only; no pixel or display transform is baked."));
  return true;
 }
public:
 Bool CreateLayout() override
 {
  SetTitle("Cyclex Scene Converter"_s);
  GroupBegin(1300,BFH_SCALEFIT|BFV_SCALEFIT,1,0,""_s,0);GroupBorderSpace(8,6,8,8);GroupSpace(0,4);
  ScrollGroupBegin(FormScroll,BFH_SCALEFIT|BFV_SCALEFIT,SCROLLGROUP_VERT|SCROLLGROUP_AUTOVERT|SCROLLGROUP_HORIZ|SCROLLGROUP_AUTOHORIZ);
  GroupBegin(1301,BFH_SCALEFIT|BFV_TOP,1,0,""_s,0);GroupSpace(0,4);
  const auto row=[&](Int32 id,const String& title)
  {GroupBegin(id,BFH_SCALEFIT|BFV_TOP,2,1,""_s,0);GroupSpace(7,0);AddStaticText(0,BFH_LEFT|BFV_TOP,128,0,title,BORDER_NONE);};
  row(1302,"Target"_s);AddRadioGroup(Family,BFH_LEFT,3);AddChild(Family,0,"Cyclex"_s);AddChild(Family,1,"Cycles (Blender names)"_s);AddChild(Family,2,"Standard Render"_s);GroupEnd();
  row(1303,"Materials"_s);AddRadioGroup(Scope,BFH_LEFT,2);AddChild(Scope,1,"All in document"_s);AddChild(Scope,0,"Selected"_s);GroupEnd();
  // One label set serves every target: rebuilding the children doubled the list on relayout.
  row(1304,"Result"_s);AddRadioGroup(Mode,BFH_LEFT,1);AddChild(Mode,0,"In place (Standard: replace materials)"_s);AddChild(Mode,1,"Copies · no reassign"_s);AddChild(Mode,2,"Copies + reassign Material Tags"_s);GroupEnd();
  AddSeparatorH(0,BFH_SCALEFIT);
  row(1305,"Scene"_s);GroupBegin(1306,BFH_LEFT,2,2,""_s,0);GroupSpace(10,2);
  AddCheckbox(LightTags,BFH_LEFT,0,0,"Lights"_s);AddCheckbox(CameraTags,BFH_LEFT,0,0,"Cameras"_s);AddCheckbox(ObjectTags,BFH_LEFT,0,0,"RS Object tags"_s);
  AddCheckbox(DisplacementTags,BFH_LEFT,0,0,"Subdivide displacement objects"_s);GroupEnd();GroupEnd();
  row(1307,"Renderer"_s);GroupBegin(1308,BFH_SCALEFIT|BFV_TOP,1,0,""_s,0);
  AddCheckbox(SwitchRenderer,BFH_LEFT,0,0,"Switch to target renderer"_s);
  AddRadioGroup(RenderMode,BFH_LEFT,2);AddChild(RenderMode,0,"Current settings"_s);AddChild(RenderMode,1,"Copy + activate"_s);GroupEnd();GroupEnd();
  row(1309,"Image texture profile"_s);AddRadioGroup(ColorPolicy,BFH_LEFT,2);AddChild(ColorPolicy,Int32(TextureColorPolicy::Auto),"Auto"_s);AddChild(ColorPolicy,Int32(TextureColorPolicy::Source),"From source"_s);GroupEnd();
  AddSeparatorH(0,BFH_SCALEFIT);
  AddButton(AdvancedToggle,BFH_LEFT,0,0,"▶ Advanced"_s);
  GroupBegin(AdvancedBody,BFH_SCALEFIT|BFV_TOP,1,0,""_s,0);GroupBorderSpace(12,2,0,4);GroupSpace(0,3);
  AddCheckbox(RereadSource,BFH_LEFT,0,0,"Reconvert retained source (copies only)"_s);
  AddCheckbox(Strict,BFH_LEFT,0,0,"Skip unsupported shading; retain images in copies"_s);
  AddCheckbox(TextureNames,BFH_LEFT,0,0,"Connect textures by filename (approximate)"_s);
  AddCheckbox(ApplyGuessed,BFH_LEFT,0,0,"Apply guessed PBR (approximate)"_s);GroupEnd();
  AddButton(ReportToggle,BFH_LEFT,0,0,"▶ Report"_s);
  GroupBegin(ReportBody,BFH_SCALEFIT|BFV_TOP,1,0,""_s,0);
  TabGroupBegin(ReportTabs,BFH_SCALEFIT|BFV_TOP,TAB_TABS);
  GroupBegin(1311,BFH_SCALEFIT|BFV_TOP,1,0,"Summary"_s,0);AddMultiLineEditText(Summary,BFH_SCALEFIT,0,110,DR_MULTILINE_READONLY|DR_MULTILINE_WORDWRAP);GroupEnd();
  GroupBegin(1312,BFH_SCALEFIT|BFV_TOP,1,0,"Image profiles"_s,0);AddListView(Audit,BFH_SCALEFIT,0,110);AddStaticText(AuditNote,BFH_SCALEFIT,0,0,""_s,BORDER_NONE);GroupEnd();
  GroupBegin(1313,BFH_SCALEFIT|BFV_TOP,1,0,"Log"_s,0);AddMultiLineEditText(Report,BFH_SCALEFIT,0,110,DR_MULTILINE_READONLY|DR_MULTILINE_WORDWRAP);GroupEnd();GroupEnd();GroupEnd();
  GroupEnd();GroupEnd();
  AddMultiLineEditText(LiveStatus,BFH_SCALEFIT,0,20,DR_MULTILINE_READONLY|DR_MULTILINE_WORDWRAP|DR_MULTILINE_NO_DARK_BACKGROUND|DR_MULTILINE_NO_BORDER);
  GroupBegin(1314,BFH_RIGHT,3,1,""_s,0);GroupSpace(6,0);
  AddButton(Analyze,BFH_LEFT,80,0,"Analyze"_s);AddButton(Run,BFH_LEFT,105,0,"Convert scene"_s);AddButton(Close,BFH_LEFT,65,0,"Close"_s);GroupEnd();GroupEnd();
  return true;
 }
 Bool InitValues() override
 {
  if(!_audit.AttachListView(this,Audit))return false;
  BaseContainer columns;for(Int32 id:{ColMaterial,ColTexture,ColSource,ColTarget,ColDecision})columns.SetInt32(id,LV_COLUMN_TEXT);
  if(!_audit.SetLayout(5,columns))return false;
  const Options defaults;
  SetInt32(Family,defaults.standard?0:1);SetInt32(Scope,defaults.all?1:0);SetInt32(Mode,Int32(defaults.action));SetInt32(ColorPolicy,Int32(defaults.colorPolicy));
  SetBool(Strict,defaults.strict);SetBool(RereadSource,defaults.rereadSource);SetBool(TextureNames,defaults.textureNames);SetBool(ApplyGuessed,defaults.applyGuessed);
  SetBool(LightTags,defaults.lightTags);SetBool(CameraTags,defaults.cameraTags);SetBool(SwitchRenderer,defaults.switchRenderer);SetBool(ObjectTags,defaults.objectTags);SetBool(DisplacementTags,defaults.displacementTags);SetInt32(RenderMode,defaults.copyRenderSettings?1:0);
  HideElement(ReportBody,!_reportOpen);SetString(ReportToggle,_reportOpen?"▼ Report"_s:"▶ Report"_s);
  HideElement(AdvancedBody,!_advanced);SetString(AdvancedToggle,_advanced?"▼ Advanced"_s:"▶ Advanced"_s);
  SetString(Report,"Analyze reads the active document. Convert scene preserves original graphs and uses one Undo. Reports contain actual captured inputs; no pixels are baked."_s);
  ConversionReport empty;if(!PopulateAudit(empty))return false;
  SetString(AuditNote,"Analyze to capture texture inputs from the current document."_s);
  _lastSummary=""_s;_reportValid=false;Busy(false);SetString(LiveStatus,"Existing graphs retained · one Undo"_s);return true;
 }
 Bool CoreMessage(Int32 id,const BaseContainer& message) override
 {
  if(id==EVMSG_CHANGE && !_busy && GeIsMainThreadAndNoDrawThread() && CheckCoreMessage(message))
  {RefreshDocument();if(_reportValid)InvalidateReport();}
  return GeDialog::CoreMessage(id,message);
 }
 Bool Command(Int32 id,const BaseContainer&) override
 {
  if(_busy)return true;
  if(id==Close){GeDialog::Close();return true;}
  if(id==ReportToggle){_reportOpen=!_reportOpen;Toggle(ReportBody,ReportToggle,_reportOpen,"Report"_s);return true;}
  if(id==AdvancedToggle){_advanced=!_advanced;Toggle(AdvancedBody,AdvancedToggle,_advanced,"Advanced"_s);return true;}
  if(id==Family || id==Scope || id==Mode || id==ColorPolicy || id==Strict || id==TextureNames || id==ApplyGuessed || id==RereadSource || id==LightTags || id==CameraTags || id==SwitchRenderer || id==ObjectTags || id==DisplacementTags || id==RenderMode)
  {RefreshOptions();InvalidateReport();return true;}
  if(id!=Analyze && id!=Run)return true;
  if(!GeIsMainThreadAndNoDrawThread())return true;
  BaseDocument *doc=GetActiveDocument();
  if(!doc){RefreshDocument();SetString(LiveStatus,"Open a document before conversion."_s);return true;}
  Int32 family=0,scope=1,mode=Int32(Action::AddSpace),policy=0;Options options;
  GetInt32(Family,family);GetInt32(Scope,scope);GetInt32(Mode,mode);GetInt32(ColorPolicy,policy);
  switch(mode)
  {
   case Int32(Action::AddSpace):options.action=Action::AddSpace;break;
   case Int32(Action::CopyOnly):options.action=Action::CopyOnly;break;
   case Int32(Action::CopyAndAssign):options.action=Action::CopyAndAssign;break;
   default:SetString(LiveStatus,"Choose a valid Result."_s);return true;
  }
  if(policy!=Int32(TextureColorPolicy::Source) && policy!=Int32(TextureColorPolicy::Auto))
   {SetString(LiveStatus,"Choose a valid Image texture profile policy."_s);return true;}
  Int32 checkedRenderMode=1;GetInt32(RenderMode,checkedRenderMode);
  if(checkedRenderMode!=0 && checkedRenderMode!=1){SetString(LiveStatus,"Choose a valid Render Settings mode."_s);return true;}
  options.native=family==2;options.standard=family==0;options.all=scope==1;options.colorPolicy=TextureColorPolicy(policy);
  GetBool(Strict,options.strict);GetBool(TextureNames,options.textureNames);GetBool(ApplyGuessed,options.applyGuessed);GetBool(RereadSource,options.rereadSource);
  GetBool(LightTags,options.lightTags);GetBool(CameraTags,options.cameraTags);GetBool(SwitchRenderer,options.switchRenderer);GetBool(ObjectTags,options.objectTags);GetBool(DisplacementTags,options.displacementTags);Int32 renderMode=1;GetInt32(RenderMode,renderMode);options.copyRenderSettings=renderMode==1;
  options.rereadSource=options.rereadSource && options.action!=Action::AddSpace;options.applyGuessed=options.textureNames && options.applyGuessed;
  if(!_reportOpen){_reportOpen=true;Toggle(ReportBody,ReportToggle,true,"Report"_s);}
  Busy(true);finally {Busy(false);};
  const String documentName=doc->GetDocumentName().GetString();
  String report;ConversionReport result;Bool failed=false;
  SetString(LiveStatus,id==Run?"Preparing conversion…"_s:"Analyzing current scene…"_s);
  iferr((options.native?ConvertToStandard(doc,options,id==Run,report,result):Convert(doc,options,id==Run,report,result)))
  {failed=true;report+=String("\n[ERROR] ")+String(err.ToString());Feedback(FeedbackLevel::Error,"converter.error"_s,String(err.ToString()));}
  GePrint(report);FeedbackContext feedback;feedback.document=documentName;Feedback(FeedbackLevel::Info,"converter.report"_s,report,feedback);
  SetString(Report,report.GetLength()>60000?report.SubStr(0,60000)+String("\nFull report in Console."):report);
  _lastSummary=result.summary;_reportValid=!failed;
  if(!PopulateAudit(result))
  {SetString(AuditNote,"Texture audit could not be populated; full input decisions are in Log / Console."_s);}
  if(failed)SetString(AuditNote,"Partial capture; conversion failed. Inspect Log before retrying."_s);
  SetString(LiveStatus,failed?"Failed — see Log."_s:
   (result.cancelled?"Cancelled before publication. Scene unchanged."_s:
   (result.changed?"Finished — see Summary. One Undo."_s:
   (id==Run?"No changes published. Inspect Summary and Log."_s:"Analysis finished. Scene unchanged."_s))));
  RefreshSummary();return true;
 }
};
