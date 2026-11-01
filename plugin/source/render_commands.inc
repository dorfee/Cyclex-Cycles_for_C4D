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
 void Refresh(){auto* doc=GetActiveDocument();auto* settings=FindRenderSettings(doc);if(_description)_description->SetObject(settings);auto* rd=doc?doc->GetActiveRenderData():nullptr;const Bool ready=rd&&rd->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE)==kCinecyclesRendererId;SetString(1,ready?"Shared scene/settings. Output and Save are handled by Cinema 4D. New routes require acceptance."_s:"Select Cinecycles as the renderer in Render Settings before starting a Cycles final render."_s);}
public:
 Bool CreateLayout() override {SetTitle("Cycles Advanced Render"_s);BaseContainer bc;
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
Bool BuildRenderDescription(const GeListNode* node,Description* desc,DESCFLAGS_DESC& flags){
 if(!node||!desc)return false;
 if(!desc->LoadDescription("vpcinecycles"_s)){FeedbackDeferred(FeedbackLevel::Error,"render.description"_s,"Could not load vpcinecycles resource; verify installed res/description and string resources."_s);return false;}
 const auto root=RenderDescId(ID_VIDEOPOSTPROPERTIES,DTYPE_GROUP);
 BaseContainer scale=GetCustomDataTypeDefault(DTYPE_LONG),scaleCycle;scale.SetString(DESC_NAME,"IPR Scale"_s);scale.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);scaleCycle.SetString(100,"Full"_s);scaleCycle.SetString(50,"1/2"_s);scaleCycle.SetString(25,"1/4"_s);scaleCycle.SetString(12,"1/8"_s);scale.SetContainer(DESC_CYCLE,scaleCycle);
 if(!desc->SetParameter(RenderDescId(CC_PREVIEW_SCALE,DTYPE_LONG),scale,RenderDescId(CC_GROUP_SAMPLING,DTYPE_GROUP)))return false;
 const Int32 qualityIds[4]={kInteractiveEdgeId,kInteractiveSamplesId,kInputResolutionId,kIprCameraId};
 const char* qualityNames[4]={"IPR Interactive Edge","IPR Interactive Samples","IPR Motion Resolution","IPR Camera Source"};
 for(unsigned i=0;i<4;++i){BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG);p.SetString(DESC_NAME,String(qualityNames[i]));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
  if(i<2){p.SetInt32(DESC_MIN,i?1:64);p.SetInt32(DESC_MAX,i?64:2048);p.SetInt32(DESC_DEFAULT,i?4:192);}else{BaseContainer cycle;cycle.SetString(0,i==2?"Progressive resolution"_s:"Render View"_s);cycle.SetString(1,i==2?"Full resolution"_s:"Final / Stage Camera"_s);p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);}
  if(!desc->SetParameter(RenderDescId(qualityIds[i],DTYPE_LONG),p,root))return false;
 }
 for(unsigned profile=0;profile<2;++profile){
  const Int32 profileId=kSettingsGroups+Int32(profile)*100;
  BaseContainer group=GetCustomDataTypeDefault(DTYPE_GROUP);group.SetString(DESC_NAME,profile?"IPR"_s:"Final Render"_s);group.SetBool(DESC_DEFAULT,true);
  if(!desc->SetParameter(RenderDescId(profileId,DTYPE_GROUP),group,root))return false;
  const char* previous=nullptr;Int32 groupId=profileId;
  for(unsigned f=0;f<render::Count;++f){const auto& d=render::definitions[f];
   if(!previous||strcmp(previous,d.group)){previous=d.group;++groupId;BaseContainer g=GetCustomDataTypeDefault(DTYPE_GROUP);g.SetString(DESC_NAME,String(d.group));g.SetBool(DESC_DEFAULT,true);if(!desc->SetParameter(RenderDescId(groupId,DTYPE_GROUP),g,RenderDescId(profileId,DTYPE_GROUP)))return false;}
   const Int32 type=d.type==render::F?DTYPE_REAL:d.type==render::B?DTYPE_BOOL:DTYPE_LONG;
   BaseContainer p=GetCustomDataTypeDefault(type);p.SetString(DESC_NAME,String(d.name));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
   if(d.type==render::F){p.SetFloat(DESC_MIN,d.minimum);p.SetFloat(DESC_MAX,d.maximum);p.SetFloat(DESC_STEP,.01);}else {p.SetInt32(DESC_MIN,Int32(d.minimum));p.SetInt32(DESC_MAX,Int32(d.maximum));p.SetInt32(DESC_STEP,1);}
   if(d.type==render::F)p.SetFloat(DESC_DEFAULT,d.initial);else if(d.type==render::B)p.SetBool(DESC_DEFAULT,d.initial!=0);else p.SetInt32(DESC_DEFAULT,Int32(d.initial));
   if(f==render::Pattern||f==render::Filter||f==render::DenoiseInputs){BaseContainer cycle;
    if(f==render::Pattern){cycle.SetString(0,"Sobol Burley"_s);cycle.SetString(1,"Tabulated Sobol"_s);cycle.SetString(2,"Blue Noise Pure"_s);cycle.SetString(3,"Blue Noise First"_s);cycle.SetString(4,"Blue Noise Round"_s);}
    else if(f==render::Filter){cycle.SetString(0,"Box"_s);cycle.SetString(1,"Gaussian"_s);cycle.SetString(2,"Blackman-Harris"_s);}
    else {cycle.SetString(0,"Color"_s);cycle.SetString(1,"Color + Albedo"_s);cycle.SetString(2,"Color + Albedo + Normal"_s);}
    p.SetContainer(DESC_CYCLE,cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);
   }
   if(!desc->SetParameter(RenderDescId(SettingId(render::Field(f),profile!=0),type),p,RenderDescId(groupId,DTYPE_GROUP)))return false;
  }
 }
 for(unsigned i=0;i<3;++i){BaseContainer p=GetCustomDataTypeDefault(DTYPE_BUTTON);p.SetString(DESC_NAME,i==2?"Team Render..."_s:i?"Cycles Advanced Render..."_s:"Render to Picture Viewer"_s);if(!desc->SetParameter(RenderDescId(i==2?kTeamButton:i?kAdvancedButton:kRenderPvButton,DTYPE_BUTTON),p,root))return false;}
 BaseContainer info=GetCustomDataTypeDefault(DTYPE_STATICTEXT);info.SetString(DESC_NAME,"[X] Stereo, user Multi-Pass, OIDN, motion blur, guiding and new volume/geometry pipelines. No automatic mode substitution."_s);
 if(!desc->SetParameter(RenderDescId(kUnsupportedText,DTYPE_STATICTEXT),info,root))return false;
 flags|=DESCFLAGS_DESC::LOADED;return true;
}
Bool RequestPictureViewer(BaseDocument* doc){
 if(!GeIsMainThreadAndNoDrawThread()||!doc||doc!=GetActiveDocument())return false;

 auto* rd=doc->GetActiveRenderData();if(!rd||rd->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE)!=kCinecyclesRendererId){Feedback(FeedbackLevel::Error,"render.renderer"_s,"Select Cinecycles in Render Settings before starting this command. The selected renderer was not changed."_s);return false;}
 // Native command owns render copies, frame range, saving and PV lifecycle.
 CallCommand(12099);return true;
}
Bool RequestTeamRender(BaseDocument* doc){
 if(!doc||doc!=GetActiveDocument()||!GeIsMainThreadAndNoDrawThread())return false;
 auto* rd=doc->GetActiveRenderData();if(!rd||rd->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE)!=kCinecyclesRendererId){Feedback(FeedbackLevel::Error,"net.renderer"_s,"Select Cinecycles in Render Settings before starting this command. No renderer substitution was made."_s);return false;}
 const Int32 nativeTeamPictureViewer=300002144;
 if(GetCommandName(nativeTeamPictureViewer).IsEmpty()){Feedback(FeedbackLevel::Error,"net.launch"_s,"Native Team Render to Picture Viewer command is unavailable in this Cinema installation. No local render was substituted."_s);return false;}
 CallCommand(nativeTeamPictureViewer);return true;
}
Bool RegisterRenderCommands(){return RegisterCommandPlugin(kCinecyclesRenderCommandId,"Render to Picture Viewer [Cinecycles]"_s,PLUGINFLAG_HIDEPLUGINMENU,nullptr,"Native Cinema render pipeline"_s,NewObjClear(PvCommand))&&RegisterCommandPlugin(kCinecyclesAdvancedCommandId,"Cycles Advanced Render"_s,PLUGINFLAG_HIDEPLUGINMENU,nullptr,"Shared Cycles settings and native render launch"_s,NewObjClear(AdvancedCommand));}
}
