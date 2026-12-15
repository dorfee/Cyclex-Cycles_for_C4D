// SPDX-License-Identifier: GPL-3.0-or-later
// Included once by renderer.cpp. SDK examples activeobject/DescriptionCustomGui
// and the existing Preview/Converter supply the modeless panel pattern.
#include "customgui_description.h"
#include "feedback.h"
#include "maxon/thread.h"
#include "lib_net.h"
#include "description/vpbase.h"
#include "save_here.h"
#include "ocio_names.h"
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
 if(!desc->LoadDescription("vpcyclex"_s)){
  FeedbackDeferred(FeedbackLevel::Error,"render.description"_s,"Could not load vpcyclex resource; verify installed res/description and string resources."_s);return false;
 }

 // First tab: Save Here (its group is declared first in vpcyclex.res, which fixes the tab order).
 if(!save_here::BuildDescription(desc,node))return false;
 const Int32 tabs[]={ID_VIDEOPOSTPROPERTIES,kTabPaths,kTabDenoising,kTabFilm,kTabMotion,presentation::Group,kTabPerformance,kTabSystem};
 const char* tabNames[]={"Sampling","Light Paths","Denoising","Film / Alpha","Motion Blur","Color / Output","Performance","System"};
 constexpr Int32 kTabCount=Int32(sizeof(tabs)/sizeof(tabs[0]));
 const auto addGroup=[&](Int32 id,const String& name,const DescID& parent,Bool opened)->Bool {
  BaseContainer group=GetCustomDataTypeDefault(DTYPE_GROUP);group.SetString(DESC_NAME,name);
  group.SetInt32(DESC_DEFAULT,opened?1:0);group.SetInt32(DESC_COLUMNS,1);
  return desc->SetParameter(RenderDescId(id,DTYPE_GROUP),group,parent);
 };
 for(Int32 i=0;i<kTabCount;++i)if(!addGroup(tabs[i],String(tabNames[i]),ConstDescIDLevel(0),true))return false;
 const auto tabFor=[](render::Field f)->Int32 {
  if(f>=render::DicingRate)return 6; // Performance > Subdivision (Blender: Render Properties > Subdivision)
  if(f>=render::MotionBlur)return 4; // Motion Blur tab (Blender: Render Properties > Motion Blur)
  if(f>=render::VolumeBounce)return 1; // Light Paths > Volumes (Blender: Light Paths + Volumes panels)
  if(f<=render::SubsetLength)return 0;
  if(f<=render::AoAdditive)return 1;
  if(f<=render::DenoiseInputs)return 2;
  if(f<=render::TransparentRoughness)return 3;
  return 6;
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
  if(d.type==render::F){p.SetFloat(DESC_MIN,d.minimum);p.SetFloat(DESC_MAX,d.maximum);p.SetFloat(DESC_STEP,.01);p.SetFloat(DESC_DEFAULT,field==render::DicingRate&&ipr?8:d.initial);}
  else if(d.type==render::B)p.SetBool(DESC_DEFAULT,d.initial!=0);
  else{p.SetInt32(DESC_MIN,Int32(d.minimum));p.SetInt32(DESC_MAX,Int32(d.maximum));p.SetInt32(DESC_STEP,1);p.SetInt32(DESC_DEFAULT,field==render::Samples?(ipr?1024:4096):Int32(d.initial));}
  if(field==render::Pattern||field==render::Filter||field==render::DenoiseInputs||field==render::MotionPosition||field==render::RollingShutter){
   BaseContainer cycle;
   if(field==render::Pattern){cycle.SetString(0,"Sobol Burley"_s);cycle.SetString(1,"Tabulated Sobol"_s);cycle.SetString(2,"Blue Noise Pure"_s);cycle.SetString(3,"Blue Noise First"_s);cycle.SetString(4,"Blue Noise Round"_s);}
   else if(field==render::MotionPosition){cycle.SetString(0,"Start on Frame"_s);cycle.SetString(1,"Center on Frame"_s);cycle.SetString(2,"End on Frame"_s);}
   else if(field==render::RollingShutter){cycle.SetString(0,"None"_s);cycle.SetString(1,"Top-Bottom"_s);}
   else if(field==render::Filter){cycle.SetString(0,"Box"_s);cycle.SetString(1,"Gaussian"_s);cycle.SetString(2,"Blackman-Harris"_s);}
   else{cycle.SetString(0,"Color"_s);cycle.SetString(1,"Color + Albedo"_s);cycle.SetString(2,"Color + Albedo + Normal"_s);}
   p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);
  }
  return desc->SetParameter(RenderDescId(SettingId(field,ipr),type),p,RenderDescId(parent,DTYPE_GROUP));
 };
 for(Int32 tab:{0,1,2,3,4,6}){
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
  else{BaseContainer cycle;cycle.SetString(0,i==2?"Progressive resolution"_s:"Render View"_s);cycle.SetString(1,i==2?"Full resolution"_s:"Final / Stage Camera"_s);if(i==2)cycle.SetString(2,"Automatic resolution"_s);p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);p.SetInt32(DESC_DEFAULT,i==2?2:0);}
  if(!desc->SetParameter(RenderDescId(qualityIds[i],DTYPE_LONG),p,RenderDescId(kIprQualityGroup,DTYPE_GROUP)))return false;
 }
 {
  // Live update policy per category. Selected objects, camera and lights always update.
  const Int32 policyIds[]={kLiveGeometryId,kLiveInstancesId,kLiveMaterialsId};
  const char* policyNames[]={"Live Update: Geometry / Deformers","Live Update: Particles / Cloner / Instances","Live Update: Materials / Textures"};
  for(unsigned i=0;i<3;++i){
   BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG),cycle;p.SetString(DESC_NAME,String(policyNames[i]));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
   cycle.SetString(0,"Live (continuous, no cache needed)"_s);cycle.SetString(1,"On Release (wait for mouse up)"_s);cycle.SetString(2,"Manual (frozen until Reload)"_s);
   p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);p.SetInt32(DESC_DEFAULT,0);
   if(!desc->SetParameter(RenderDescId(policyIds[i],DTYPE_LONG),p,RenderDescId(kIprQualityGroup,DTYPE_GROUP)))return false;
  }
  // A long hold in On Release still refreshes the deferred categories at this interval.
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG);p.SetString(DESC_NAME,"On Release: Refresh While Held (ms, 0 = off)"_s);
  p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);p.SetInt32(DESC_MIN,0);p.SetInt32(DESC_MAX,60000);p.SetInt32(DESC_STEP,100);p.SetInt32(DESC_DEFAULT,1000);
  if(!desc->SetParameter(RenderDescId(kLiveReleaseRefreshId,DTYPE_LONG),p,RenderDescId(kIprQualityGroup,DTYPE_GROUP)))return false;
 }
 // Shared document presentation, not a second set of worker/profile settings.
 // Stage order = processing order: Scene Linear -> Corrections (Exposure, Gamma,
 // Saturation, each with its own switch) -> Tone Mapping (view) -> Display transform.
 struct ColorRow {Int32 id,type;const char* name;Float minimum,maximum,initial;};
 const ColorRow rows[]={
  {presentation::CorrectionsEnabled,DTYPE_BOOL,"Corrections",0,0,1},
  {presentation::ExposureEnabled,DTYPE_BOOL,"Exposure On",0,0,1},
  {presentation::Exposure,DTYPE_REAL,"Exposure EV",-20,20,0},
  {presentation::GammaEnabled,DTYPE_BOOL,"Gamma On",0,0,1},
  {presentation::Gamma,DTYPE_REAL,"Gamma",.1,4,1},
  {presentation::SaturationEnabled,DTYPE_BOOL,"Saturation On",0,0,1},
  {presentation::Saturation,DTYPE_REAL,"Saturation",0,2,1},
  {presentation::ToneEnabled,DTYPE_BOOL,"Tone Mapping",0,0,1},
  {presentation::DisplayEnabled,DTYPE_BOOL,"Display Transform",0,0,1},
  {presentation::ConfigSource,DTYPE_LONG,"OCIO Config",0,0,1},
  {presentation::ConfigFile,DTYPE_FILENAME,"Custom OCIO config file",0,0,0},
  {presentation::ConfigFileName,DTYPE_STRING,"Config File",0,0,0},
  {presentation::ConfigBrowse,DTYPE_BUTTON,"",0,0,0},
  {presentation::DocumentSettings,DTYPE_BUTTON,"",0,0,0},
  {presentation::DisplayName,DTYPE_LONG,"Display",0,0,0},
  {presentation::ViewName,DTYPE_LONG,"View",0,0,0},
  {presentation::ViewPrecision,DTYPE_LONG,"View Precision",0,0,0}};
 for(const ColorRow& row:rows){
  BaseContainer p=GetCustomDataTypeDefault(row.type);p.SetString(DESC_NAME,String(row.name));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(row.type==DTYPE_BOOL)p.SetBool(DESC_DEFAULT,row.initial!=0);
  if(row.id==presentation::ConfigFile){p.SetBool(DESC_HIDE,true);}
  if(row.id==presentation::ConfigFileName){p.SetBool(DESC_EDITABLE,false);}
  if(row.id==presentation::ConfigBrowse){p.SetString(DESC_NAME,"Browse..."_s);}
  if(row.id==presentation::DocumentSettings){p.SetString(DESC_NAME,"Color Management..."_s);}
  if(row.id==presentation::ConfigSource){
   BaseContainer cycle;cycle.SetString(0,"Document"_s);cycle.SetString(1,"C4D / Redshift (ACES)"_s);
   cycle.SetString(2,"Blender (AgX, Filmic)"_s);cycle.SetString(3,"Custom File..."_s);
   p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);p.SetInt32(DESC_DEFAULT,1); // C4D / Redshift (ACES)
  }
  if(row.id==presentation::DisplayName||row.id==presentation::ViewName){
   // Dropdown of the IPR config's names (cached); the container keeps the name as text.
   const BaseContainer* settings=node?&static_cast<const BaseList2D*>(node)->GetDataInstanceRef():nullptr;
   BaseDocument* doc=node?const_cast<BaseDocument*>(node->GetDocument()):nullptr;
   presentation::OcioNames names;
   if(settings&&doc)names=presentation::Names(doc,presentation::Read(settings));
   const Bool display=row.id==presentation::DisplayName;
   const String fallback=display?names.display:names.view;
   BaseContainer cycle;cycle.SetString(0,String("Default")+(fallback.IsPopulated()?String(" (")+fallback+String(")"):String()));
   const auto& list=display?names.displays:names.views;
   for(Int i=0;i<list.GetCount();++i)cycle.SetString(save_here::kNameBase+Int32(i),list[i]);
   const String stored=settings?settings->GetString(row.id):String();
   if(stored.IsPopulated()&&presentation::IndexOf(list,stored)==NOTOK)cycle.SetString(save_here::kMissingName,stored+String(" (missing in this config)"));
   p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);p.SetInt32(DESC_DEFAULT,0);
  }
  if(row.id==presentation::ViewPrecision){
   BaseContainer cycle;cycle.SetString(presentation::PrecisionFast,"Fast (65^3 LUT, up to 8/255 off)"_s);
   cycle.SetString(presentation::PrecisionExact,"Exact (OCIO per pixel, slower)"_s);
   p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);p.SetInt32(DESC_DEFAULT,presentation::PrecisionFast);
  }
  if(row.type==DTYPE_REAL){p.SetFloat(DESC_MIN,row.minimum);p.SetFloat(DESC_MAX,row.maximum);p.SetFloat(DESC_DEFAULT,row.initial);p.SetFloat(DESC_STEP,row.id==presentation::Gamma?.01:.05);if(row.id==presentation::Gamma){p.SetFloat(DESC_MINSLIDER,.5);p.SetFloat(DESC_MAXSLIDER,1.5);}}
  if(!desc->SetParameter(RenderDescId(row.id,row.type),p,RenderDescId(presentation::Group,DTYPE_GROUP)))return false;
 }
 // Processing: the chain as a column, one stage per row (a single line overflowed the panel).
 // Values come from GetDParameter, so they follow the stage switches without rebuilding the description.
 if(!addGroup(presentation::ProcessingGroup,"Processing"_s,RenderDescId(presentation::Group,DTYPE_GROUP),true))return false;
 for(Int32 i=0;i<presentation::kStageCount;++i){
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_STATICTEXT);p.SetString(DESC_NAME,String(presentation::StageName(i)));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(!desc->SetParameter(RenderDescId(presentation::StageRows+i,DTYPE_STATICTEXT),p,RenderDescId(presentation::ProcessingGroup,DTYPE_GROUP)))return false;
 }
 {
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG),cycle;p.SetString(DESC_NAME,"Device"_s);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);p.SetInt32(DESC_DEFAULT,cinema::Int32(cinecycles::backend::kDefault));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  cycle.SetString(CC_DEVICE_CPU,"CPU"_s);cycle.SetString(cinema::Int32(cinecycles::backend::kGpu),String(cinecycles::backend::kGpuName));p.SetContainer(DESC_CYCLE,cycle);
  if(!desc->SetParameter(RenderDescId(CC_DEVICE,DTYPE_LONG),p,RenderDescId(kTabSystem,DTYPE_GROUP)))return false;
 }
 for(unsigned i=0;i<2;++i){BaseContainer p=GetCustomDataTypeDefault(DTYPE_BUTTON);p.SetString(DESC_NAME,i?"Team Render..."_s:"Cyclex Advanced Render..."_s);if(!desc->SetParameter(RenderDescId(i?kTeamButton:kAdvancedButton,DTYPE_BUTTON),p,RenderDescId(kTabSystem,DTYPE_GROUP)))return false;}
 // Not connected yet: one row per item (a single long line overflowed the panel).
 {
  const char* notConnectedRows[]={"Not connected yet [X]:","  Stereo rendering","  User Multi-Pass","  OIDN","  Path guiding","  New volume / geometry pipelines","No automatic mode substitution."};
  for(Int32 i=0;i<Int32(sizeof(notConnectedRows)/sizeof(notConnectedRows[0]));++i)
  {
   BaseContainer info=GetCustomDataTypeDefault(DTYPE_STATICTEXT);info.SetString(DESC_NAME,String(notConnectedRows[i]));
   if(!desc->SetParameter(RenderDescId(kUnsupportedRows+i,DTYPE_STATICTEXT),info,RenderDescId(kTabSystem,DTYPE_GROUP)))return false;
  }
 }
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
