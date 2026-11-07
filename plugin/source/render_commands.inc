// SPDX-License-Identifier: GPL-3.0-or-later
// Included once by renderer.cpp. SDK examples activeobject/DescriptionCustomGui
// and the existing Preview/Converter supply the modeless panel pattern.
#include "customgui_description.h"
#include "feedback.h"
#include "maxon/thread.h"
#include "lib_net.h"
#include "description/vpbase.h"
namespace cinecycles {
namespace {
inline DescID RenderDescId(Int32 id,Int32 type){return DescID::Create(DescLevel(id,type,0));}
class AdvancedDialog final:public GeDialog {
 DescriptionCustomGui* _description=nullptr;
 void Refresh(){auto* doc=GetActiveDocument();auto* settings=FindRenderSettings(doc);if(_description)_description->SetObject(settings);auto* rd=doc?doc->GetActiveRenderData():nullptr;const Bool ready=rd&&rd->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE)==kCinecyclesRendererId;SetString(1,ready?"Shared scene/settings. Output and Save are handled by Cinema 4D. New routes require acceptance."_s:"Select Cyclex as the renderer in Render Settings before starting a Cycles final render."_s);}
public:
 Bool CreateLayout() override {SetTitle("Cyclex Advanced Render"_s);BaseContainer bc;
  AddStaticText(1,BFH_SCALEFIT,0,0,"Shared scene/settings. Output and Save are handled by Cinema 4D. Runtime support is listed in Feedback."_s,0);
  _description=static_cast<DescriptionCustomGui*>(AddCustomGui(2,CUSTOMGUI_DESCRIPTION,String(),BFH_SCALEFIT|BFV_SCALEFIT,680,500,bc));return _description!=nullptr;}
 Bool InitValues() override {Refresh();return true;}
 Bool CoreMessage(Int32 id,const BaseContainer& bc) override {if(id==EVMSG_CHANGE&&CheckCoreMessage(bc)&&GeIsMainThreadAndNoDrawThread())Refresh();return GeDialog::CoreMessage(id,bc);}
 void DestroyWindow() override {if(_description)_description->SetObject(nullptr);_description=nullptr;GeDialog::DestroyWindow();}
};
class AdvancedCommand final:public CommandData {AdvancedDialog _dialog;public:
 Bool Execute(BaseDocument*,GeDialog*) override{return _dialog.Open(DLG_TYPE::ASYNC,kCinecyclesAdvancedCommandId,-1,-1,760,650);}
 Bool RestoreLayout(void* secret) override{return _dialog.RestoreLayout(kCinecyclesAdvancedCommandId,0,secret);}
};
class PvCommand final:public CommandData {public:Bool Execute(BaseDocument* doc,GeDialog*) override{return RequestPictureViewer(doc);}};
}
// Public Description top-level groups use parent DescLevel(0), so Cinema owns
// the tab buttons. Child groups retain the existing settings IDs and values.
Bool BuildRenderDescription(const GeListNode* node,Description* desc,DESCFLAGS_DESC& flags){
 if(!node||!desc)return false;
 if(!desc->LoadDescription("vpcinecycles"_s)){
  FeedbackDeferred(FeedbackLevel::Error,"render.description"_s,"Could not load vpcinecycles resource; verify installed res/description and string resources."_s);return false;
 }
 const Int32 tabs[]={ID_VIDEOPOSTPROPERTIES,kTabPaths,kTabDenoising,kTabFilm,presentation::Group,kTabPerformance,kTabSystem};
 const char* tabNames[]={"Sampling","Light Paths","Denoising","Film / Alpha","Color / Output","Performance","System"};
 const auto addGroup=[&](Int32 id,const String& name,const DescID& parent,Bool opened)->Bool {
  BaseContainer group=GetCustomDataTypeDefault(DTYPE_GROUP);group.SetString(DESC_NAME,name);
  group.SetInt32(DESC_DEFAULT,opened?1:0);group.SetInt32(DESC_COLUMNS,1);
  return desc->SetParameter(RenderDescId(id,DTYPE_GROUP),group,parent);
 };
 for(Int32 i=0;i<7;++i)if(!addGroup(tabs[i],String(tabNames[i]),ConstDescIDLevel(0),true))return false;
 const auto tabFor=[](render::Field f)->Int32 {
  if(f<=render::SubsetLength)return 0;
  if(f<=render::AoAdditive)return 1;
  if(f<=render::DenoiseInputs)return 2;
  if(f<=render::TransparentRoughness)return 3;
  return 5;
 };
 // Picture Viewer stays one click away in the first tab.
 {
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_BUTTON);p.SetString(DESC_NAME,"Render to Picture Viewer"_s);
  if(!desc->SetParameter(RenderDescId(kRenderPvButton,DTYPE_BUTTON),p,RenderDescId(tabs[0],DTYPE_GROUP)))return false;
 }
 // One shared profile (the existing Final IDs): no per-tab Final/IPR split. Only the
 // Blender-style viewport noise/quality fields keep an IPR value, in one IPR-only group.
 const auto addField=[&](render::Field field,Bool ipr,Int32 parent)->Bool {
  const auto& d=render::definitions[field];
  const Int32 type=d.type==render::F?DTYPE_REAL:d.type==render::B?DTYPE_BOOL:DTYPE_LONG;
  String label(d.name);
#if defined(__APPLE__)
  if(field==render::Denoise)label="Denoise (OpenImageDenoise)"_s; // same toggle; the macOS worker runs OIDN on Metal/CPU
#endif
  BaseContainer p=GetCustomDataTypeDefault(type);p.SetString(DESC_NAME,label);p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(d.type==render::F){p.SetFloat(DESC_MIN,d.minimum);p.SetFloat(DESC_MAX,d.maximum);p.SetFloat(DESC_STEP,.01);p.SetFloat(DESC_DEFAULT,d.initial);}
  else if(d.type==render::B)p.SetBool(DESC_DEFAULT,d.initial!=0);
  else{p.SetInt32(DESC_MIN,Int32(d.minimum));p.SetInt32(DESC_MAX,Int32(d.maximum));p.SetInt32(DESC_STEP,1);p.SetInt32(DESC_DEFAULT,field==render::Samples?(ipr?1024:4096):Int32(d.initial));}
  if(field==render::Pattern||field==render::Filter||field==render::DenoiseInputs){
   BaseContainer cycle;
   if(field==render::Pattern){cycle.SetString(0,"Sobol Burley"_s);cycle.SetString(1,"Tabulated Sobol"_s);cycle.SetString(2,"Blue Noise Pure"_s);cycle.SetString(3,"Blue Noise First"_s);cycle.SetString(4,"Blue Noise Round"_s);}
   else if(field==render::Filter){cycle.SetString(0,"Box"_s);cycle.SetString(1,"Gaussian"_s);cycle.SetString(2,"Blackman-Harris"_s);}
   else{cycle.SetString(0,"Color"_s);cycle.SetString(1,"Color + Albedo"_s);cycle.SetString(2,"Color + Albedo + Normal"_s);}
   p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);
  }
  return desc->SetParameter(RenderDescId(SettingId(field,ipr),type),p,RenderDescId(parent,DTYPE_GROUP));
 };
 for(Int32 tab:{0,1,2,3,5}){
  const char* previous=nullptr;Int32 groupId=kProfileLayoutBase+tab*20;
  for(unsigned f=0;f<render::Count;++f){
   const auto field=render::Field(f);if(tabFor(field)!=tab)continue;const auto& d=render::definitions[f];
   if(!previous||strcmp(previous,d.group)){
    previous=d.group;++groupId;
    if(!addGroup(groupId,String(d.group),RenderDescId(tabs[tab],DTYPE_GROUP),true))return false;
   }
   if(!addField(field,false,groupId))return false;
  }
 }
#if defined(__APPLE__)
 {
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_BOOL);p.SetString(DESC_NAME,"OptiX Denoising (NVIDIA only, not on macOS)"_s);
  p.SetBool(DESC_DEFAULT,false);p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(!desc->SetParameter(RenderDescId(kOptixUnavailableId,DTYPE_BOOL),p,RenderDescId(kTabDenoising,DTYPE_GROUP)))return false;
 }
#endif
 // IPR-only, explicitly separated: never read by Picture Viewer, Team Render or Save.
 if(!addGroup(kIprQualityGroup,"IPR only (RenderView) - not used by Final"_s,RenderDescId(tabs[0],DTYPE_GROUP),true))return false;
 {
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_BOOL);p.SetString(DESC_NAME,"Preview with Final settings"_s);
  p.SetBool(DESC_DEFAULT,false);p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(!desc->SetParameter(RenderDescId(kIprUseFinalId,DTYPE_BOOL),p,RenderDescId(kIprQualityGroup,DTYPE_GROUP)))return false;
 }
 for(unsigned f=0;f<render::Count;++f)if(IprOnly(render::Field(f)) && !addField(render::Field(f),true,kIprQualityGroup))return false;
 {
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG),cycle;p.SetString(DESC_NAME,"IPR Scale"_s);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);
  cycle.SetString(100,"Full"_s);cycle.SetString(50,"1/2"_s);cycle.SetString(25,"1/4"_s);cycle.SetString(12,"1/8"_s);p.SetContainer(DESC_CYCLE,cycle);
  p.SetInt32(DESC_DEFAULT,50);p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(!desc->SetParameter(RenderDescId(CC_PREVIEW_SCALE,DTYPE_LONG),p,RenderDescId(kIprQualityGroup,DTYPE_GROUP)))return false;
 }
 const Int32 qualityIds[]={kInteractiveEdgeId,kInteractiveSamplesId,kInputResolutionId,kIprCameraId};
 const char* qualityNames[]={"Interactive Edge","Interactive Samples","Motion Resolution","Camera Source"};
 for(unsigned i=0;i<4;++i){
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG);p.SetString(DESC_NAME,String(qualityNames[i]));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(i<2){p.SetInt32(DESC_MIN,i?1:64);p.SetInt32(DESC_MAX,i?64:2048);p.SetInt32(DESC_DEFAULT,i?4:192);}
  else{BaseContainer cycle;cycle.SetString(0,i==2?"Progressive resolution"_s:"Render View"_s);cycle.SetString(1,i==2?"Full resolution"_s:"Final / Stage Camera"_s);p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);p.SetInt32(DESC_DEFAULT,0);}
  if(!desc->SetParameter(RenderDescId(qualityIds[i],DTYPE_LONG),p,RenderDescId(kIprQualityGroup,DTYPE_GROUP)))return false;
 }
 // Shared document presentation, not a second set of worker/profile settings.
 const Int32 ids[]={presentation::CorrectionsEnabled,presentation::DisplayEnabled,presentation::ToneEnabled,presentation::ConfigFile,presentation::DisplayName,presentation::ViewName,presentation::Exposure,presentation::Gamma,presentation::Saturation};
 const Int32 types[]={DTYPE_BOOL,DTYPE_BOOL,DTYPE_BOOL,DTYPE_FILENAME,DTYPE_STRING,DTYPE_STRING,DTYPE_REAL,DTYPE_REAL,DTYPE_REAL};
 const char* names[]={"Color Corrections","Display / output transform","Tone Mapping / OCIO view","OCIO config (empty = document; ACES/Blender menu in RenderView Look)","Display name (empty = document)","View name (empty = document)","Exposure EV (before view)","Gamma (before view)","Saturation (before view)"};
 for(Int32 i=0;i<9;++i){
  BaseContainer p=GetCustomDataTypeDefault(types[i]);p.SetString(DESC_NAME,String(names[i]));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(i<3)p.SetBool(DESC_DEFAULT,true);
  if(i>=6){p.SetFloat(DESC_MIN,i==6?-20:i==7?.1:0);p.SetFloat(DESC_MAX,i==6?20:i==7?4:2);p.SetFloat(DESC_DEFAULT,i==6?0:1);p.SetFloat(DESC_STEP,.05);}
  if(!desc->SetParameter(RenderDescId(ids[i],types[i]),p,RenderDescId(presentation::Group,DTYPE_GROUP)))return false;
 }
 {
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_STRING);p.SetString(DESC_NAME,"Processing"_s);p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(!desc->SetParameter(RenderDescId(presentation::Info,DTYPE_STRING),p,RenderDescId(presentation::Group,DTYPE_GROUP)))return false;
 }
 {
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG),cycle;p.SetString(DESC_NAME,"Device"_s);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);p.SetInt32(DESC_DEFAULT,cinema::Int32(cinecycles::backend::kDefault));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  cycle.SetString(CC_DEVICE_CPU,"CPU"_s);cycle.SetString(cinema::Int32(cinecycles::backend::kGpu),String(cinecycles::backend::kGpuName));p.SetContainer(DESC_CYCLE,cycle);
  if(!desc->SetParameter(RenderDescId(CC_DEVICE,DTYPE_LONG),p,RenderDescId(kTabSystem,DTYPE_GROUP)))return false;
 }
 for(unsigned i=0;i<2;++i){BaseContainer p=GetCustomDataTypeDefault(DTYPE_BUTTON);p.SetString(DESC_NAME,i?"Team Render..."_s:"Cyclex Advanced Render..."_s);if(!desc->SetParameter(RenderDescId(i?kTeamButton:kAdvancedButton,DTYPE_BUTTON),p,RenderDescId(kTabSystem,DTYPE_GROUP)))return false;}
 BaseContainer info=GetCustomDataTypeDefault(DTYPE_STATICTEXT);info.SetString(DESC_NAME,"[X] Stereo, user Multi-Pass, OIDN, motion blur, guiding and new volume/geometry pipelines. No automatic mode substitution."_s);
 if(!desc->SetParameter(RenderDescId(kUnsupportedText,DTYPE_STATICTEXT),info,RenderDescId(kTabSystem,DTYPE_GROUP)))return false;
 flags|=DESCFLAGS_DESC::LOADED;return true;
}
Bool RequestPictureViewer(BaseDocument* doc){
 if(!GeIsMainThreadAndNoDrawThread()||!doc||doc!=GetActiveDocument())return false;

 auto* rd=doc->GetActiveRenderData();if(!rd||rd->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE)!=kCinecyclesRendererId){Feedback(FeedbackLevel::Error,"render.renderer"_s,"Select Cyclex in Render Settings before starting this command. The selected renderer was not changed."_s);return false;}
 // Native command owns render copies, frame range, saving and PV lifecycle.
 CallCommand(12099);return true;
}
Bool RequestTeamRender(BaseDocument* doc){
 if(!doc||doc!=GetActiveDocument()||!GeIsMainThreadAndNoDrawThread())return false;
 auto* rd=doc->GetActiveRenderData();if(!rd||rd->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE)!=kCinecyclesRendererId){Feedback(FeedbackLevel::Error,"net.renderer"_s,"Select Cyclex in Render Settings before starting this command. No renderer substitution was made."_s);return false;}
 const Int32 nativeTeamPictureViewer=300002144;
 if(GetCommandName(nativeTeamPictureViewer).IsEmpty()){Feedback(FeedbackLevel::Error,"net.launch"_s,"Native Team Render to Picture Viewer command is unavailable in this Cinema installation. No local render was substituted."_s);return false;}
 CallCommand(nativeTeamPictureViewer);return true;
}
Bool RegisterRenderCommands(){return RegisterCommandPlugin(kCinecyclesRenderCommandId,"Render to Picture Viewer [Cyclex]"_s,PLUGINFLAG_HIDEPLUGINMENU,nullptr,"Native Cinema render pipeline"_s,NewObjClear(PvCommand))&&RegisterCommandPlugin(kCinecyclesAdvancedCommandId,"Cyclex Advanced Render"_s,PLUGINFLAG_HIDEPLUGINMENU,nullptr,"Shared Cycles settings and native render launch"_s,NewObjClear(AdvancedCommand));}
}
