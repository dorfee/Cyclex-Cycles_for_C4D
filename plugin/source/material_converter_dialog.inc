// SPDX-License-Identifier: GPL-3.0-or-later
// Native, modeless GeDialog. Owned report strings only; no document pointers
// survive a Command call. Cinema owns focus, scrolling, theme and docking.
class Dialog final : public GeDialog
{
 Bool _busy=false,_advanced=false,_reportValid=false;
 Int32 _nextIcon=2000;
 String _lastSummary;
 SimpleListView _audit;
 enum { Family=1000,Scope,Mode,Strict,TextureNames,Analyze,Run,Close,Report,ApplyGuessed,RereadSource,DocumentLabel,LightTags,CameraTags,SwitchRenderer,
  ColorPolicy,ResultNote,ColorNote,AdvancedToggle,AdvancedBody,FormScroll,ReportTabs,Summary,Audit,AuditNote,LiveStatus };
 enum { ColMaterial=1,ColTexture,ColSource,ColTarget,ColDecision };
 void ResultLabels()
 {
  Int32 family=0,mode=0;GetInt32(Family,family);GetInt32(Mode,mode);
  FreeChildren(Mode);
  for(Action action:{Action::AddSpace,Action::CopyOnly,Action::CopyAndAssign})AddChild(Mode,Int32(action),ResultName(action,family==0));
  SetInt32(Mode,mode);
 }
 void Help(Int32 id,Int32 height=34)
 {
  AddMultiLineEditText(id,BFH_SCALEFIT,0,height,DR_MULTILINE_READONLY|DR_MULTILINE_WORDWRAP|DR_MULTILINE_NO_DARK_BACKGROUND|DR_MULTILINE_NO_BORDER);
 }
 void Icon(const char *name)
 {
  BaseContainer settings;settings.SetBool(BITMAPBUTTON_BUTTON,false);
  settings.SetBool(BITMAPBUTTON_NOBORDERDRAW,true);settings.SetBool(BITMAPBUTTON_NO_COLOR_INFO,true);
  settings.SetInt32(BITMAPBUTTON_FORCE_SIZE,18);
  auto *gui=static_cast<BitmapButtonCustomGui*>(AddCustomGui(_nextIcon++,CUSTOMGUI_BITMAPBUTTON,""_s,BFH_LEFT|BFV_CENTER,20,20,settings));
  if(gui && !gui->SetImage(GeGetPluginPath()+"res"_s+"icons"_s+(String("converter_")+String(name)+String(".png"))))
   FeedbackDeferred(FeedbackLevel::Warning,"converter.icon"_s,String("Cannot load converter icon: ")+String(name));
 }
 void Heading(const char *icon,const String& text)
 {
  GroupBegin(0,BFH_SCALEFIT,2,1,""_s,0);GroupSpace(6,0);
  Icon(icon);AddStaticText(0,BFH_SCALEFIT|BFV_CENTER,0,20,text,BORDER_NONE);GroupEnd();
 }
 void ActionButton(Int32 id,const char *icon,const String& text)
 {
  BaseContainer settings;settings.SetBool(BITMAPBUTTON_BUTTON,true);
  settings.SetInt32(BITMAPBUTTON_BORDER,BORDER_THIN_OUT);settings.SetInt32(BITMAPBUTTON_OUTBORDER,BORDER_THIN_OUT);
  settings.SetInt32(BITMAPBUTTON_FORCE_SIZE,18);settings.SetString(BITMAPBUTTON_STRING,text);
  settings.SetString(BITMAPBUTTON_TOOLTIP,text);settings.SetBool(BITMAPBUTTON_DISABLE_FADING,true);
  auto *gui=static_cast<BitmapButtonCustomGui*>(AddCustomGui(id,CUSTOMGUI_BITMAPBUTTON,text,BFH_SCALEFIT|BFV_CENTER,110,30,settings));
  if(gui && !gui->SetImage(GeGetPluginPath()+"res"_s+"icons"_s+(String("converter_")+String(icon)+String(".png"))))
   FeedbackDeferred(FeedbackLevel::Warning,"converter.icon"_s,String("Cannot load converter action icon: ")+String(icon));
 }
 void RefreshSummary()
 {
  Int32 family=0,scope=1,mode=Int32(Action::AddSpace),policy=0;
  Bool lights=true,cameras=true,renderer=true;
  GetInt32(Family,family);GetInt32(Scope,scope);GetInt32(Mode,mode);GetInt32(ColorPolicy,policy);
  GetBool(LightTags,lights);GetBool(CameraTags,cameras);GetBool(SwitchRenderer,renderer);
  String text=String("Target: ")+String(family?"Cycles (Blender)":"Cyclex")+String("\nMaterials: ")+String(scope?"All in this document":"Selected in Material Manager")+
   String("\nResult: ")+ResultName(Action(mode),family==0)+String("\nTexture input: ")+String(policy?"Auto; data maps Non-Color":"From source node; missing -> Auto; data maps Non-Color")+
   String("\nLights: ")+String(lights?"add missing tags, Override OFF":"unchanged")+String("; Cameras: ")+String(cameras?"add missing tags, Override OFF":"unchanged")+
   String("\nRenderer: ")+String(renderer?"switch to Cyclex on Convert":"unchanged")+String("\n");
  if(_lastSummary.IsPopulated())text+=String(_reportValid?"\nLast run:\n":"\nLast run (may be out of date; Analyze again):\n")+_lastSummary;
  else text+="\nAnalyze reads the current document without publishing changes. Convert scene uses one Undo.\n"_s;
  SetString(Summary,text);
 }
 void InvalidateReport()
 {
  _reportValid=false;
  SetString(LiveStatus,"Settings or scene changed. Analyze again to refresh the report."_s);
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
  SetString(ResultNote,copies?(mode==Int32(Action::CopyOnly)?
   "Copies remain unassigned. Original materials and Material Tags are retained."_s:
   "Creates copies and reassigns Material Tags. Original materials are retained."_s):
   "Adds a graph inside source materials. Material Tag assignments stay unchanged."_s);
  SetString(ColorNote,policy?
   "Auto delegates input decoding to Image Texture. Data maps use Non-Color. Display and tonemapping are unchanged."_s:
   "Preserve sRGB / Linear sRGB / Raw from source nodes. Missing -> Auto. Unsupported profiles block that material; choose Auto explicitly."_s);
  RefreshSummary();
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
  for(Int32 id:{Family,Scope,Mode,Strict,TextureNames,Close,LightTags,CameraTags,SwitchRenderer,ColorPolicy,AdvancedToggle})Enable(id,!value);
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
  _nextIcon=2000;SetTitle("Cyclex Scene Converter"_s);
  GroupBegin(1300,BFH_SCALEFIT|BFV_SCALEFIT,1,0,""_s,0);GroupBorderSpace(12,8,12,10);GroupSpace(0,8);
  Heading("brand","Cyclex | Scene Converter"_s);
  AddStaticText(DocumentLabel,BFH_SCALEFIT,0,20,""_s,BORDER_NONE);
  ScrollGroupBegin(FormScroll,BFH_SCALEFIT|BFV_SCALEFIT,SCROLLGROUP_VERT|SCROLLGROUP_AUTOVERT|SCROLLGROUP_HORIZ|SCROLLGROUP_AUTOHORIZ,0,370);
  GroupBegin(1301,BFH_SCALEFIT,1,0,""_s,0);GroupBorderSpace(0,0,8,4);GroupSpace(0,10);
  GroupBegin(1302,BFH_SCALEFIT,2,1,""_s,0);GroupSpace(20,0);
  GroupBegin(1303,BFH_SCALEFIT,1,0,""_s,0);Heading("node_material","Target"_s);
  AddRadioGroup(Family,BFH_SCALEFIT,1);AddChild(Family,0,"Cyclex — Cinema / RS style"_s);AddChild(Family,1,"Cycles (Blender) — Blender style"_s);GroupEnd();
  GroupBegin(1304,BFH_SCALEFIT,1,0,""_s,0);Heading("material","Materials"_s);
  AddRadioGroup(Scope,BFH_SCALEFIT,1);AddChild(Scope,0,"Selected in Material Manager"_s);AddChild(Scope,1,"All materials in this document"_s);GroupEnd();GroupEnd();
  AddSeparatorH(0,BFH_SCALEFIT);
  GroupBegin(1305,BFH_SCALEFIT,1,0,""_s,0);Heading("duplicate","Result"_s);
  AddRadioGroup(Mode,BFH_SCALEFIT,1);AddChild(Mode,Int32(Action::AddSpace),ResultName(Action::AddSpace));
  AddChild(Mode,Int32(Action::CopyOnly),ResultName(Action::CopyOnly));AddChild(Mode,Int32(Action::CopyAndAssign),ResultName(Action::CopyAndAssign));
  Help(ResultNote);GroupEnd();
  AddSeparatorH(0,BFH_SCALEFIT);
  GroupBegin(1306,BFH_SCALEFIT,1,0,""_s,0);Heading("render_still","Scene"_s);
  GroupBegin(1307,BFH_SCALEFIT,3,1,""_s,0);GroupSpace(16,0);
  GroupBegin(1308,BFH_SCALEFIT,2,1,""_s,0);Icon("outliner_ob_light");AddCheckbox(LightTags,BFH_SCALEFIT,0,0,"Lights"_s);GroupEnd();
  GroupBegin(1309,BFH_SCALEFIT,2,1,""_s,0);Icon("outliner_ob_camera");AddCheckbox(CameraTags,BFH_SCALEFIT,0,0,"Cameras"_s);GroupEnd();
  AddCheckbox(SwitchRenderer,BFH_SCALEFIT,0,0,"Switch to Cyclex Renderer"_s);GroupEnd();
  AddStaticText(0,BFH_SCALEFIT,0,0,"Add missing tags with Override OFF. Lights and cameras use the whole document."_s,BORDER_NONE);GroupEnd();
  AddSeparatorH(0,BFH_SCALEFIT);
  GroupBegin(1310,BFH_SCALEFIT,1,0,""_s,0);Heading("color","Texture Color Space"_s);
  AddRadioGroup(ColorPolicy,BFH_SCALEFIT,2);AddChild(ColorPolicy,Int32(TextureColorPolicy::Source),"From source node"_s);AddChild(ColorPolicy,Int32(TextureColorPolicy::Auto),"Auto"_s);
  Help(ColorNote,42);
  AddStaticText(0,BFH_SCALEFIT,0,0,"Original image -> source profile / Auto -> Scene Linear"_s,BORDER_NONE);GroupEnd();
  AddButton(AdvancedToggle,BFH_LEFT,0,24,""_s);
  GroupBegin(AdvancedBody,BFH_SCALEFIT,1,0,""_s,0);GroupBorderSpace(8,0,8,0);GroupSpace(0,6);
  AddCheckbox(RereadSource,BFH_SCALEFIT,0,0,"Reconvert retained source into new copies; keep existing Cycles graphs"_s);
  AddCheckbox(Strict,BFH_SCALEFIT,0,0,"Skip unsupported shading; retain images in copies"_s);
  AddCheckbox(TextureNames,BFH_SCALEFIT,0,0,"Connect textures by filename (approximate)"_s);
  AddCheckbox(ApplyGuessed,BFH_SCALEFIT,0,0,"Apply guessed PBR using Result mode (approximate)"_s);GroupEnd();
  GroupEnd();GroupEnd(); // form and its scroll group
  TabGroupBegin(ReportTabs,BFH_SCALEFIT|BFV_SCALEFIT,TAB_TABS);
  GroupBegin(1311,BFH_SCALEFIT|BFV_SCALEFIT,1,0,"Summary"_s,0);
  AddMultiLineEditText(Summary,BFH_SCALEFIT|BFV_SCALEFIT,0,170,DR_MULTILINE_READONLY|DR_MULTILINE_WORDWRAP);GroupEnd();
  GroupBegin(1312,BFH_SCALEFIT|BFV_SCALEFIT,1,0,"Texture audit"_s,0);
  AddListView(Audit,BFH_SCALEFIT|BFV_SCALEFIT,0,170);AddStaticText(AuditNote,BFH_SCALEFIT,0,0,""_s,BORDER_NONE);GroupEnd();
  GroupBegin(1313,BFH_SCALEFIT|BFV_SCALEFIT,1,0,"Log"_s,0);
  AddMultiLineEditText(Report,BFH_SCALEFIT|BFV_SCALEFIT,0,170,DR_MULTILINE_READONLY|DR_MULTILINE_WORDWRAP);GroupEnd();GroupEnd();
  Help(LiveStatus);
  GroupBegin(1314,BFH_SCALEFIT,3,1,""_s,0);GroupSpace(8,0);
  ActionButton(Analyze,"viewzoom","Analyze"_s);ActionButton(Run,"node","Convert scene"_s);AddButton(Close,BFH_SCALEFIT,0,30,"Close"_s);GroupEnd();GroupEnd();
  return true;
 }
 Bool InitValues() override
 {
  if(!_audit.AttachListView(this,Audit))return false;
  BaseContainer columns;for(Int32 id:{ColMaterial,ColTexture,ColSource,ColTarget,ColDecision})columns.SetInt32(id,LV_COLUMN_TEXT);
  if(!_audit.SetLayout(5,columns))return false;
  const Options defaults;
  SetInt32(Family,defaults.standard?0:1);SetInt32(Scope,defaults.all?1:0);SetInt32(Mode,Int32(defaults.action));SetInt32(ColorPolicy,Int32(defaults.colorPolicy));ResultLabels();
  SetBool(Strict,defaults.strict);SetBool(RereadSource,defaults.rereadSource);SetBool(TextureNames,defaults.textureNames);SetBool(ApplyGuessed,defaults.applyGuessed);
  SetBool(LightTags,defaults.lightTags);SetBool(CameraTags,defaults.cameraTags);SetBool(SwitchRenderer,defaults.switchRenderer);
  HideElement(AdvancedBody,!_advanced);SetString(AdvancedToggle,_advanced?"▼ Fallback & reconversion"_s:"▶ Fallback & reconversion"_s);
  SetString(Report,"Analyze reads the active document. Convert scene preserves original graphs and uses one Undo. Reports contain actual captured inputs; no pixels are baked."_s);
  ConversionReport empty;if(!PopulateAudit(empty))return false;
  SetString(AuditNote,"Analyze to capture texture inputs from the current document."_s);
  _lastSummary=""_s;_reportValid=false;Busy(false);SetString(LiveStatus,"Existing graphs preserved. Convert scene uses one Undo."_s);return true;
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
  if(id==AdvancedToggle)
  {_advanced=!_advanced;HideElement(AdvancedBody,!_advanced);SetString(AdvancedToggle,_advanced?"▼ Fallback & reconversion"_s:"▶ Fallback & reconversion"_s);LayoutChanged(FormScroll);return true;}
  if(id==Family || id==Scope || id==Mode || id==ColorPolicy || id==Strict || id==TextureNames || id==ApplyGuessed || id==RereadSource || id==LightTags || id==CameraTags || id==SwitchRenderer)
  {if(id==Family)ResultLabels();RefreshOptions();InvalidateReport();return true;}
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
   {SetString(LiveStatus,"Choose a valid Texture Color Space policy."_s);return true;}
  options.standard=family==0;options.all=scope==1;options.colorPolicy=TextureColorPolicy(policy);
  GetBool(Strict,options.strict);GetBool(TextureNames,options.textureNames);GetBool(ApplyGuessed,options.applyGuessed);GetBool(RereadSource,options.rereadSource);
  GetBool(LightTags,options.lightTags);GetBool(CameraTags,options.cameraTags);GetBool(SwitchRenderer,options.switchRenderer);
  options.rereadSource=options.rereadSource && options.action!=Action::AddSpace;options.applyGuessed=options.textureNames && options.applyGuessed;
  Busy(true);finally {Busy(false);};
  const String documentName=doc->GetDocumentName().GetString();
  String report;ConversionReport result;Bool failed=false;
  SetString(LiveStatus,id==Run?"Preparing conversion…"_s:"Analyzing current scene…"_s);
  iferr(Convert(doc,options,id==Run,report,result))
  {failed=true;report+=String("\n[ERROR] ")+String(err.ToString());Feedback(FeedbackLevel::Error,"converter.error"_s,String(err.ToString()));}
  GePrint(report);FeedbackContext feedback;feedback.document=documentName;Feedback(FeedbackLevel::Info,"converter.report"_s,report,feedback);
  SetString(Report,report.GetLength()>60000?report.SubStr(0,60000)+String("\nFull report in Console."):report);
  _lastSummary=result.summary;_reportValid=!failed;
  if(!PopulateAudit(result))
  {SetString(AuditNote,"Texture audit could not be populated; full input decisions are in Log / Console."_s);}
  if(failed)SetString(AuditNote,"Partial capture; conversion failed. Inspect Log before retrying."_s);
  SetString(LiveStatus,failed?"Conversion / analysis failed. Inspect Log; input settings are retained."_s:
   (result.cancelled?"Cancelled before publication. Scene unchanged."_s:
   (result.changed?"Conversion finished. Inspect Summary for skipped materials; one Undo restores changes."_s:
   (id==Run?"No changes published. Inspect Summary and Log."_s:"Analysis finished. Scene unchanged."_s))));
  RefreshSummary();return true;
 }
};
