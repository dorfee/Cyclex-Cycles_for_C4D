// SPDX-License-Identifier: GPL-3.0-or-later
// Native VideoPost/description/token/image encoder adapter. No private UI/codecs.
#include "save_here.h"
#include "extra_layout.h"
#include "image_output.h"
#include "../../shared/aov.h"
#include "../../core/worker_client.h"
#include "maxon/utilities/undef_win_macros.h"
#include "lib_token.h"
#include "customgui_filename.h"
#include "feedback.h"
namespace cinecycles::save_here {
namespace {
#if defined(_WIN32)
maxon::Result<void> NativePath(const Filename& file,wchar_t (&out)[32768]) {
 iferr_scope;maxon::Utf16CharBuffer text;file.GetString().GetUtf16(text) iferr_return;
 if(text.GetCount()>=32768)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
 for(Int i=0;i<text.GetCount();++i){if(text[i]=='$')return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unresolved output token."));out[i]=wchar_t(text[i]);}
 out[text.GetCount()]=0;return maxon::OK;
}
maxon::Result<Filename> Canonical(const Filename& file,const Filename& base) {
 iferr_scope;
 wchar_t source[32768]{},path[32768]{};NativePath(file,source) iferr_return;
 if(!(source[0]&&source[1]==':'&&(source[2]=='\\'||source[2]=='/'))&&!(source[0]=='\\'&&source[1]=='\\')) {
  if(!base.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Use an absolute path for an unsaved document."));
  const Filename resolved=base+file.GetString();NativePath(resolved,source) iferr_return;
 }
 const DWORD count=GetFullPathNameW(source,32768,path,nullptr);
 if(!count||count>=32768)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot resolve output path."));
 return Filename(String(reinterpret_cast<const maxon::Utf16Char*>(path)));
}
#else
// UTF-8 POSIX path; tokens must already be resolved, as on Windows.
maxon::Result<void> NativePath(const Filename& file,char (&out)[32768]) {
 const String text=file.GetString();
 Int32 position=0;
 if(text.FindFirst(String("$"),&position))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unresolved output token."));
 const Int32 size=text.GetCString(out,sizeof(out),STRINGENCODING::UTF8);
 if(size<=0||size>=Int32(sizeof(out))-1)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
 return maxon::OK;
}
// Lexical normalisation like GetFullPathNameW: resolves "." and "..", no symlink or
// existence check (the output file usually does not exist yet).
maxon::Result<Filename> Canonical(const Filename& file,const Filename& base) {
 iferr_scope;
 char source[32768]{};NativePath(file,source) iferr_return;
 if(source[0]!='/') {
  if(!base.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Use an absolute path for an unsaved document."));
  const Filename resolved=base+file.GetString();NativePath(resolved,source) iferr_return;
  if(source[0]!='/')return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot resolve output path."));
 }
 char path[32768]{};Int length=0;
 const char* p=source;
 while(*p) {
  while(*p=='/')++p;
  const char* start=p;while(*p&&*p!='/')++p;
  const Int part=Int(p-start);
  if(!part||(part==1&&start[0]=='.'))continue;
  if(part==2&&start[0]=='.'&&start[1]=='.'){while(length>0&&path[length-1]!='/')--length;if(length>0)--length;continue;}
  if(length+1+part>=Int(sizeof(path)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
  path[length++]='/';memcpy(path+length,start,size_t(part));length+=part;
 }
 if(!length)path[length++]='/';
 path[length]=0;
 String text;text.SetCString(path,length,STRINGENCODING::UTF8);
 return Filename(text);
}
#endif
}
// ---- Description (first Render Settings tab "Save Here") -------------------------------
namespace {
Bool AddGroup(Description* desc,Int32 id,const char* name,Int32 parent,Bool opened) {
 BaseContainer group=GetCustomDataTypeDefault(DTYPE_GROUP);group.SetString(DESC_NAME,String(name));
 group.SetInt32(DESC_DEFAULT,opened?1:0);group.SetInt32(DESC_COLUMNS,1);
 return desc->SetParameter(DescID::Create(DescLevel(id,DTYPE_GROUP,0)),group,parent?DescID::Create(DescLevel(parent,DTYPE_GROUP,0)):ConstDescIDLevel(0));
}
Bool AddRow(Description* desc,Int32 group,Int32 id,Int32 type,const String& name,const BaseContainer* cycle=nullptr) {
 BaseContainer p=GetCustomDataTypeDefault(type);p.SetString(DESC_NAME,name);p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
 if(cycle){p.SetContainer(DESC_CYCLE,*cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);}
 return desc->SetParameter(DescID::Create(DescLevel(id,type,0)),p,DescID::Create(DescLevel(group,DTYPE_GROUP,0)));
}
}
// Native AOV selection. Cinema Save owns all file/encoder settings.
Bool BuildAov(Description* desc) {
 const Int32 tab=CC_TAB_AOV;
 if(!AddGroup(desc,tab,"AOV",0,true))return false;
 if(!AddGroup(desc,GroupAovMain,"Output",tab,true))return false;
 {
  BaseContainer mode;mode.SetString(AovEnabled,String("Enabled"));mode.SetString(AovDisabled,String("Disabled"));
  if(!AddRow(desc,GroupAovMain,AovMode,DTYPE_LONG,String("Mode"),&mode))return false;
  if(!AddRow(desc,GroupAovMain,AovSummary,DTYPE_STRING,String("Result")))return false;
 }
 // Connected passes: one compact row each = [on] [Multi-Pass layer name, default = short label].
 {
  const Int32 group=GroupPassBase;
  BaseContainer g=GetCustomDataTypeDefault(DTYPE_GROUP);g.SetString(DESC_NAME,String("Passes (tick = send to Multi-Pass, name = layer name)"));g.SetInt32(DESC_DEFAULT,1);g.SetInt32(DESC_COLUMNS,2);
  if(!desc->SetParameter(DescID::Create(DescLevel(group,DTYPE_GROUP,0)),g,DescID::Create(DescLevel(tab,DTYPE_GROUP,0))))return false;
  for(UInt i=0;i<aov::kCount;++i) {
   if(!aov::Connected(unsigned(i)))continue;
   if(!AddRow(desc,group,PassEnabledId(i),DTYPE_BOOL,PassLabel(i)))return false;
   if(!AddRow(desc,group,PassNameId(i),DTYPE_STRING,String("")))return false;
  }
 }
 // Light Groups: one Combined pass per Light Group name of the Cyclex Light / Object tags.
 if(!AddGroup(desc,GroupAovLightGroups,"Light Groups",tab,true))return false;
 if(!AddRow(desc,GroupAovLightGroups,AovLightGroups,DTYPE_BOOL,String("Light Group passes (one per name in Cyclex tags, layer LG_<name>)")))return false;
 if(!AddRow(desc,GroupAovLightGroups,AovLightRemainder,DTYPE_BOOL,String("Remainder (lights, emission and World without a group, layer LG_Remainder)")))return false;
 {
  BaseContainer button=GetCustomDataTypeDefault(DTYPE_BUTTON);button.SetString(DESC_NAME,String("Refresh Multi-Pass layers (after adding/renaming Light Groups)"));
  if(!desc->SetParameter(DescID::Create(DescLevel(AovRefreshLayers,DTYPE_BUTTON,0)),button,DescID::Create(DescLevel(GroupAovLightGroups,DTYPE_GROUP,0))))return false;
 }
 // Puzzle Mattes: R/G/B = objects whose Cyclex Object tag Pass Index matches (antialiased, from Cryptomatte).
 {
  BaseContainer g=GetCustomDataTypeDefault(DTYPE_GROUP);g.SetString(DESC_NAME,String("Puzzle Matte (Pass Index from Cyclex Object tag; 0 = channel unused)"));
  g.SetInt32(DESC_DEFAULT,1);g.SetInt32(DESC_COLUMNS,4);
  if(!desc->SetParameter(DescID::Create(DescLevel(GroupAovMattes,DTYPE_GROUP,0)),g,DescID::Create(DescLevel(tab,DTYPE_GROUP,0))))return false;
  for(UInt k=0;k<kMatteSlots;++k){
   if(!AddRow(desc,GroupAovMattes,MatteId(k,0),DTYPE_BOOL,MatteName(k)))return false;
   for(UInt c=0;c<3;++c){
    BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG);p.SetString(DESC_NAME,String(c==0?"R":(c==1?"G":"B")));
    p.SetInt32(DESC_MIN,0);p.SetInt32(DESC_MAX,Int32(extra::kMaxPassId));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
    if(!desc->SetParameter(DescID::Create(DescLevel(MatteId(k,1+c),DTYPE_LONG,0)),p,DescID::Create(DescLevel(GroupAovMattes,DTYPE_GROUP,0))))return false;
   }
  }
 }
 // Interpretation of the native Z layer.
 if(!AddGroup(desc,GroupAovZ,"Z options",tab,false))return false;
 {
  BaseContainer cycle;cycle.SetString(DepthAuto,String("Normalized, auto range (this frame's nearest..farthest; changes per frame)"));
  cycle.SetString(DepthNormalized,String("Normalized 0..1 (Minimum/Maximum Depth, background 1)"));
  cycle.SetString(DepthDistance,String("Distance (scene cm, background 0; for compositing, needs OpenEXR)"));
  if(!AddRow(desc,GroupAovZ,AovDepthMode,DTYPE_LONG,String("Depth Mode"),&cycle))return false;
  for(Int32 id:{AovDepthNear,AovDepthFar}){
   BaseContainer range=GetCustomDataTypeDefault(DTYPE_REAL);range.SetString(DESC_NAME,String(id==AovDepthNear?"Minimum Depth":"Maximum Depth"));
   range.SetInt32(DESC_UNIT,DESC_UNIT_METER);range.SetFloat(DESC_MIN,0);range.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
   if(!desc->SetParameter(DescID::Create(DescLevel(id,DTYPE_REAL,0)),range,DescID::Create(DescLevel(GroupAovZ,DTYPE_GROUP,0))))return false;
  }
  if(!AddRow(desc,GroupAovZ,AovDepthInvert,DTYPE_BOOL,String("Invert (near = white)")))return false;
 }
 // Not connected yet (need extra scene export): readonly list.
 if(!AddGroup(desc,GroupAov,"Not connected yet",tab,false))return false;
 for(UInt i=0;i<aov::kCount;++i) {
  if(aov::Connected(unsigned(i)))continue;
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_STATICTEXT);
  p.SetString(DESC_NAME,String("[X] ")+String(aov::catalog[i].name)+String(" — ")+String(aov::catalog[i].requirement));
  if(!desc->SetParameter(DescID::Create(DescLevel(AovNotConnected+Int32(i),DTYPE_STATICTEXT,0)),p,DescID::Create(DescLevel(GroupAov,DTYPE_GROUP,0))))return false;
 }
 return true;
}
Bool BuildDescription(Description* desc) {
 if(!desc)return false;
 if(!AddGroup(desc,CC_TAB_SAVEHERE,"Save Here",0,true))return false;
 const Int32 tab=CC_TAB_SAVEHERE;
 // Filter 1: file
 if(!AddGroup(desc,GroupFile,"File",tab,true))return false;
 if(!AddRow(desc,GroupFile,Save,DTYPE_BOOL,String("Save Here (write a file after the final render)")))return false;
 {
  BaseContainer file=GetCustomDataTypeDefault(DTYPE_FILENAME);file.SetString(DESC_NAME,String("File"));
  file.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);file.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_FILENAME);
  file.SetBool(FILENAME_TOKENPOPUP,true);file.SetBool(FILENAME_SAVE,true);
  if(!desc->SetParameter(DescID::Create(DescLevel(File,DTYPE_FILENAME,0)),file,DescID::Create(DescLevel(GroupFile,DTYPE_GROUP,0))))return false;
 }
 {
  BaseContainer cycle;cycle.SetString(FILTER_PNG,String("PNG"));cycle.SetString(FILTER_EXR,String("OpenEXR"));
  if(!AddRow(desc,GroupFile,Format,DTYPE_LONG,String("Format"),&cycle))return false;
  BaseContainer bits;bits.SetString(8,String("8 Bit/Channel"));bits.SetString(16,String("16 Bit/Channel"));bits.SetString(32,String("32 Bit Float/Channel"));
  if(!AddRow(desc,GroupFile,Depth,DTYPE_LONG,String("Depth (PNG 8/16, EXR 16/32)"),&bits))return false;
 }
 if(!AddRow(desc,GroupFile,ExrTag,DTYPE_BOOL,String("Tag EXR with its color space (chromaticities)")))return false;
 if(!AddRow(desc,GroupFile,Overwrite,DTYPE_BOOL,String("Overwrite Existing Files")))return false;
 // Filter 2: alpha
 if(!AddGroup(desc,GroupAlpha,"Alpha",tab,true))return false;
 if(!AddRow(desc,GroupAlpha,Alpha,DTYPE_BOOL,String("Alpha Channel (embedded RGBA)")))return false;
 if(!AddRow(desc,GroupAlpha,Straight,DTYPE_BOOL,String("Straight Alpha (PNG; EXR is associated)")))return false;
 if(!AddRow(desc,GroupAlpha,Separate,DTYPE_BOOL,String("Separate Alpha (extra _alpha file)")))return false;
 // Filter 3: colour. Each stage has its own switch; a stage runs only when the common
 // Color / Output tab stage is on as well.
 if(!AddGroup(desc,GroupColor,"Color stages",tab,true))return false;
 {
  BaseContainer cycle;cycle.SetString(OutputMatch,String("Match RenderView (the shared Look)"));
  cycle.SetString(OutputLinear,String("Scene Linear (raw: no grade, no view)"));cycle.SetString(OutputCustom,String("Custom (Look with its own stage switches)"));
  if(!AddRow(desc,GroupColor,Output,DTYPE_LONG,String("Color of the file"),&cycle))return false;
 }
 if(!AddRow(desc,GroupColor,StageExposure,DTYPE_BOOL,String("Exposure stage (Custom)")))return false;
 if(!AddRow(desc,GroupColor,StageGamma,DTYPE_BOOL,String("Gamma stage (Custom)")))return false;
 if(!AddRow(desc,GroupColor,StageSaturation,DTYPE_BOOL,String("Saturation stage (Custom)")))return false;
 if(!AddRow(desc,GroupColor,StageTone,DTYPE_BOOL,String("Tone Mapping / view stage (Custom)")))return false;
 if(!AddRow(desc,GroupColor,StageDisplay,DTYPE_BOOL,String("Display transform stage (Custom)")))return false;
 if(!AddRow(desc,GroupColor,Dither,DTYPE_BOOL,String("[X] Dithering (not connected)")))return false;
 if(!AddRow(desc,GroupColor,PostEffects,DTYPE_BOOL,String("[X] RenderView Post Effects (not connected)")))return false;
 // Filter 4: processing chain (AOVs have their own tab)
 if(!AddGroup(desc,GroupInfo,"Processing",tab,true))return false;
 if(!AddRow(desc,GroupInfo,Summary,DTYPE_STRING,String("Chain")))return false;
 return BuildAov(desc);
}
String FileDescription(const BaseContainer& b) {
 const auto o=Effective(b);
 const Bool grade=o.corrections&&(o.exposureOn||o.gammaOn||o.saturationOn);
 const Bool exr=b.GetInt32(Format,FILTER_PNG)==FILTER_EXR;
 if(!o.display)
  return String(grade?"Scene Linear + grade":"Scene Linear")+(exr?String(""):String(" (PNG will look dark; EXR is the usual choice)"));
 if(!o.tone)return String(grade?"Display-referred, unmapped (no tone mapping) + grade":"Display-referred, unmapped (no tone mapping)")+(exr?String(" (not for compositing)"):String(""));
 return String("Tonemapped display-referred (")+(o.viewName.IsPopulated()?o.viewName:String("document view"))+String(")")+(grade?String(" + grade"):String(""))+(exr?String(" (not for compositing)"):String(""));
}
String Chain(const BaseContainer& b) {
 const auto o=Effective(b);
 const Bool linear=OutputMode(b)==OutputLinear;
 const Bool exposure=o.corrections&&o.exposureOn,gamma=o.corrections&&o.gammaOn,saturation=o.corrections&&o.saturationOn,
  display=o.display,tone=o.tone;
 String corrections;
 if(exposure)corrections+=String("Exposure");
 if(gamma){if(corrections.IsPopulated())corrections+=String(", ");corrections+=String("Gamma");}
 if(saturation){if(corrections.IsPopulated())corrections+=String(", ");corrections+=String("Saturation");}
 const String color=linear?String("Scene Linear: OCIO rendering space (e.g. ACEScg) or Linear Rec.709, no view"):
  (tone?String("View (tone mapping)"):String("Tonemap OFF"))+String(" -> ")+(display?String("Display"):String("Linear"));
 const Bool exr=b.GetInt32(Format,FILTER_PNG)==FILTER_EXR;
 return String("WRITES: ")+FileDescription(b)+String(" | Scene Linear -> ")+(corrections.IsPopulated()?String("Corrections (")+corrections+String(")"):String("Corrections OFF"))+
  String(" -> ")+color+String(" -> ")+
  (b.GetBool(Alpha,true)?(StraightFor(b)?String("Straight RGBA"):(exr?String("Associated RGBA (EXR convention)"):String("Associated RGBA"))):String("RGB"))+
  String(" -> ")+(exr?String("EXR "):String("PNG "))+String::IntToString(b.GetInt32(Depth,16))+
  String(" | no checker; no RenderView layers; AOV: see the AOV tab");
}
String AovChain(const BaseContainer& b,Bool cinemaMultiPass) {
 if(!AovActive(b))return String("AOV is Disabled.");
 const UInt64 mask=MultiPassMask(b);
 if(!mask)return String("AOV is Enabled, but every pass is Off.");
 String names;
 for(UInt i=0;i<aov::kCount;++i)if(mask&(UInt64(1)<<i)){if(names.IsPopulated())names+=String(", ");names+=PassName(b,i);}
 return String("Cinema AOV: ")+names+(cinemaMultiPass?
  String(" | Names and enabled passes sync automatically. File settings: Cinema Save > Multi-Pass Image."):
  String(" | Cinema Multi-Pass is OFF. Enable it in Render Settings > Multi-Pass. File settings: Save > Multi-Pass Image."));
}
Bool Default(const BaseContainer& b,Int32 id,GeData& out) {
 const Int32 pass=PassOf(id);
 if(pass>=0){ // always normalized: stale values of another type never reach the UI
  const Int32 slot=(id-AovPassBase)%4;
  if(slot==3)out=GeData(PassName(b,UInt(pass)));else if(slot==2)out=GeData(PassEnabled(b,UInt(pass)));else return false;
  return true;
 }
 if(b.GetDataPointer(id))return false;
 if(id==AovLightGroups||id==AovLightRemainder){out=GeData(false);return true;}
 {const Int32 matte=MatteOf(id);if(matte>=0){const Int32 slot=(id-AovMatteBase)%4;out=slot?GeData(Int32(matte*3+slot)):GeData(false);return true;}}
 if(id==File){out=GeData(Filename());return true;}
 if(id==Format){out=GeData(Int32(FILTER_PNG));return true;}
 if(id==Depth){out=GeData(Int32(16));return true;}
 if(id==Output||id==AovCompression||id==AovStorage){out=GeData(Int32(0));return true;}
 if(id==AovDepthMode){out=GeData(Int32(DepthAuto));return true;}
 if(id==AovMode){out=GeData(AovDisabled);return true;}
 if(id==AovFile){out=GeData(Filename(String("$prj_AOV")));return true;}
 if(id==AovOverwrite||id==AovMultiPart||id==AovAutoCrop){out=GeData(false);return true;}
 if(id==AovDepthNear){out=GeData(Float(0));return true;}
 if(id==AovDepthFar){out=GeData(Float(10000));return true;}
 if(id==Alpha||id==Straight||id==ExrTag||(id>=StageExposure&&id<=StageDisplay)){out=GeData(true);return true;}
 if(id==Save||id==Separate||id==Dither||id==Overwrite||id==PostEffects||id==AovDepthInvert){out=GeData(false);return true;}
 return false;
}
Bool Enabling(const BaseContainer& b,Int32 key) {
 if(key==Summary||key==AovSummary||key==Dither||key==PostEffects||key==AovMultiPart||key==AovAutoCrop||key==AovCompression||key==AovStorage)return false;
 // AOV tab: independent of Save Here, gated by its own Mode.
 if(key==AovMode)return true;
 const Bool aovOn=AovActive(b);
 if(key==AovFile||key==AovOverwrite)return false; // retired custom AOV file settings
 {const Int32 pass=PassOf(key);if(pass>=0)return aovOn;}
 if(key==AovLightGroups)return aovOn;
 if(key==AovLightRemainder)return aovOn&&b.GetBool(AovLightGroups,false);
 if(key==AovRefreshLayers)return aovOn&&b.GetBool(AovLightGroups,false);
 {const Int32 matte=MatteOf(key);if(matte>=0)return aovOn&&((key-AovMatteBase)%4==0||b.GetBool(MatteId(UInt(matte),0),false));}
 const Bool zOn=aovOn&&PassOutput(b,0)!=PassOff;
 if(key==AovDepthMode)return zOn;
 if(key==AovDepthNear||key==AovDepthFar)return zOn&&b.GetInt32(AovDepthMode,DepthAuto)==DepthNormalized;
 if(key==AovDepthInvert)return zOn&&b.GetInt32(AovDepthMode,DepthAuto)!=DepthDistance;
 if(key==Save)return true;
 if(!b.GetBool(Save,false))return false;
 // Straight also shapes the RGB file when only Separate Alpha is written.
 if(key==Straight)return (b.GetBool(Alpha,true)||b.GetBool(Separate,false))&&b.GetInt32(Format,FILTER_PNG)!=FILTER_EXR;
 if(key==ExrTag)return b.GetInt32(Format,FILTER_PNG)==FILTER_EXR;
 if(key>=StageExposure&&key<=StageDisplay&&OutputMode(b)!=OutputCustom)return false;
 if(key==StageTone)return b.GetBool(StageDisplay,true);
 return true;
}
Bool SyncMultiPass(BaseVideoPost* renderer) {
 BaseDocument* doc=renderer?renderer->GetDocument():nullptr;
 if(!doc)return true; // detached descriptions/clones have no native output list
 // Find this node's owner, including child RenderData; active RenderData can be another preset.
 RenderData* owner=nullptr;
 for(RenderData* rd=doc->GetFirstRenderData();rd&&!owner;) {
  for(BaseVideoPost* vp=rd->GetFirstVideoPost();vp;vp=vp->GetNext())if(vp==renderer){owner=rd;break;}
  if(rd->GetDown())rd=rd->GetDown();
  else{while(rd&&!rd->GetNext())rd=rd->GetUp();if(rd)rd=rd->GetNext();}
 }
 if(!owner)return true;
 const auto& settings=renderer->GetDataInstanceRef();
 const UInt64 mask=MultiPassMask(settings);
 ExtraLayout extraLayout;
 iferr(BuildExtra(settings,doc,extraLayout))return false;
 const Bool extraOn=!extra::Empty(extraLayout.spec);
 MultipassObject* existing[aov::kCount]{};
 MultipassObject* pending[aov::kCount]{};
 finally {for(auto* mp:pending)if(mp){BaseList2D* owned=mp;BaseList2D::Free(owned);}};
 for(MultipassObject* mp=owner->GetFirstMultipass();mp;mp=mp->GetNext()) {
  const auto& b=mp->GetDataInstanceRef();
  if(b.GetInt32(MULTIPASSOBJECT_TYPE)!=VPBUFFER_AOV)continue;
  const Int32 index=b.GetInt32(MULTIPASSOBJECT_AOVBUFFER)-1;
  if(index>=0&&index<Int32(aov::kCount)&&aov::Connected(unsigned(index)))existing[index]=mp;
 }
 for(UInt i=0;i<aov::kCount;++i)if((mask&(UInt64(1)<<i))&&!existing[i]) {
  pending[i]=static_cast<MultipassObject*>(MultipassObject::Alloc(Zmultipass));
  if(!pending[i])return false;
  auto& b=pending[i]->GetDataInstanceRef();
  b.SetInt32(MULTIPASSOBJECT_TYPE,VPBUFFER_AOV);b.SetInt32(MULTIPASSOBJECT_AOVBUFFER,BufferId(i));
  pending[i]->SetName(PassName(settings,i));
 }
 // MSG_DESCRIPTION_POSTSETPARAMETER runs inside Cinema's parameter Undo block.
 // Add native list/flag changes there; do not start a second nested Undo block.
 auto& output=owner->GetDataInstanceRef();
 if((mask||extraOn)&&(!output.GetBool(RDATA_MULTIPASS_ENABLE)||!output.GetBool(RDATA_MULTIPASS_SUFFIX)||!output.GetBool(RDATA_MULTIPASS_USERNAMES))) {
  doc->AddUndo(UNDOTYPE::CHANGE,owner);
  output.SetBool(RDATA_MULTIPASS_ENABLE,true);output.SetBool(RDATA_MULTIPASS_SUFFIX,true);output.SetBool(RDATA_MULTIPASS_USERNAMES,true);
 }
 for(UInt i=0;i<aov::kCount;++i) {
  if(pending[i]){auto* mp=pending[i];owner->InsertMultipass(mp,nullptr);doc->AddUndo(UNDOTYPE::NEWOBJ,mp);pending[i]=nullptr;}
 }
 // Update all matching entries (also handles duplicates created by earlier manual setup).
 for(MultipassObject* mp=owner->GetFirstMultipass();mp;mp=mp->GetNext()) {
  const auto& b=mp->GetDataInstanceRef();
  if(b.GetInt32(MULTIPASSOBJECT_TYPE)!=VPBUFFER_AOV)continue;
  const Int32 index=b.GetInt32(MULTIPASSOBJECT_AOVBUFFER)-1;
  if(index<0||index>=Int32(aov::kCount)||!aov::Connected(unsigned(index)))continue;
  const Bool enabled=(mask&(UInt64(1)<<UInt(index)))!=0;
  const String name=PassName(settings,UInt(index));
  if(mp->GetName()==name&&mp->GetBit(BIT_VPDISABLED)==!enabled)continue;
  doc->AddUndo(UNDOTYPE::CHANGE,mp);
  mp->SetName(name);if(enabled)mp->DelBit(BIT_VPDISABLED);else mp->SetBit(BIT_VPDISABLED);
 }
 // Light Group / Puzzle Matte layers: create missing entries, rename, disable the ones no longer requested.
 for(Int plane=0;plane<extraLayout.buffers.GetCount();++plane) {
  const Int32 buffer=extraLayout.buffers[plane];Bool found=false;
  for(MultipassObject* mp=owner->GetFirstMultipass();mp&&!found;mp=mp->GetNext()) {
   const auto& b=mp->GetDataInstanceRef();
   found=b.GetInt32(MULTIPASSOBJECT_TYPE)==VPBUFFER_AOV&&b.GetInt32(MULTIPASSOBJECT_AOVBUFFER)==buffer;
  }
  if(found)continue;
  auto* mp=static_cast<MultipassObject*>(MultipassObject::Alloc(Zmultipass));
  if(!mp)return false;
  auto& b=mp->GetDataInstanceRef();b.SetInt32(MULTIPASSOBJECT_TYPE,VPBUFFER_AOV);b.SetInt32(MULTIPASSOBJECT_AOVBUFFER,buffer);
  mp->SetName(extraLayout.layers[plane]);owner->InsertMultipass(mp,nullptr);doc->AddUndo(UNDOTYPE::NEWOBJ,mp);
 }
 for(MultipassObject* mp=owner->GetFirstMultipass();mp;mp=mp->GetNext()) {
  const auto& b=mp->GetDataInstanceRef();
  if(b.GetInt32(MULTIPASSOBJECT_TYPE)!=VPBUFFER_AOV)continue;
  const Int32 buffer=b.GetInt32(MULTIPASSOBJECT_AOVBUFFER);
  if(!IsExtraBufferId(buffer))continue;
  Int plane=-1;for(Int i=0;i<extraLayout.buffers.GetCount();++i)if(extraLayout.buffers[i]==buffer){plane=i;break;}
  const Bool enabled=plane>=0;
  const String name=enabled?extraLayout.layers[plane]:mp->GetName();
  if(mp->GetName()==name&&mp->GetBit(BIT_VPDISABLED)==!enabled)continue;
  doc->AddUndo(UNDOTYPE::CHANGE,mp);
  mp->SetName(name);if(enabled)mp->DelBit(BIT_VPDISABLED);else mp->SetBit(BIT_VPDISABLED);
 }
 owner->Message(MSG_UPDATE);EventAdd();return true;
}
maxon::Result<void> Prepare(Job& out,BaseVideoPost* renderer,VideoPostStruct* vps,Bool region) {
 iferr_scope;
 // Optional legacy beauty writer. AOV saving is exclusively owned by Cinema.
 const auto& b=renderer->GetDataInstanceRef();
 Bool beauty=b.GetBool(Save,false);
 // Save Here switched on without a File is a missing setting, not a reason to stop the render
 // (Multi-Pass layers and AOV files still work): report it and write no Save Here file.
 if(beauty&&!b.GetFilename(File).IsPopulated()){
  FeedbackContext context;context.document=vps->doc->GetDocumentName().GetString();
  FeedbackDeferred(FeedbackLevel::Warning,String("save_here.no_file"),String("Save Here is on but File is empty: no Save Here file is written; the render continues. Set File (e.g. ren/$prj) or turn Save Here off."),context);
  beauty=false;
 }
 if(!beauty)return maxon::OK;
 auto* rd=vps->doc->GetActiveRenderData();
 if(vps->net||region)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Save Here currently requires a local full frame; turn it off for Region/Team Render."));
 if(beauty&&(b.GetBool(Dither)||b.GetBool(PostEffects)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Dithering and RenderView Post Effects are not connected yet."));
 const BaseContainer effective=vps->render->GetRenderData();
 const Int32 frame=vps->time.GetFrame(vps->fps);
 const RenderPathData data(vps->doc,rd,&effective,vps->doc->GetTakeData()?vps->doc->GetTakeData()->GetCurrentTake():nullptr,frame);
 String digits=String::IntToString(frame);
 while(digits.GetLength()<4)digits=String("0")+digits;
 if(beauty) {
  out.format=b.GetInt32(Format,FILTER_PNG);out.depth=b.GetInt32(Depth,16);
  if(!((out.format==FILTER_PNG&&(out.depth==8||out.depth==16))||(out.format==FILTER_EXR&&(out.depth==16||out.depth==32))))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Select PNG8/16 or EXR16/32 explicitly."));
  out.separate=b.GetBool(Separate,false);out.alpha=b.GetBool(Alpha,true);out.straight=StraightFor(b);out.overwrite=b.GetBool(Overwrite,false);
  const Filename authored=b.GetFilename(File);
  if(!authored.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Save Here: File is empty."));
  // Cinema rule: folders are relative to the document and created when missing ("ren/$prj"
  // writes into <project>/ren/). The file name is the frame number, 4 digits (0001), with the
  // format extension. A literal name before the tokens ("beauty/shot") gives "shot_0001.exr";
  // a token-only name ("$prj") gives "0001.exr".
  const Filename converted=FilenameConvertTokens(authored,&data);
  // Split the path text ourselves: Filename::GetDirectory() drops the folder of a relative path
  // ("ren/shot/shot" must stay ren/shot/ + shot_0000.png, relative to the project).
  const auto splitPath=[](const String& text,String& folderText,String& nameText) {
   Int32 cut=-1;
   for(Int32 i=text.GetLength()-1;i>=0;--i){const UInt32 c=UInt32(text[i]);if(c=='/'||c=='\\'){cut=i;break;}}
   folderText=cut>=0?text.SubStr(0,cut+1):String(); // keeps the trailing separator
   nameText=cut>=0?text.SubStr(cut+1,text.GetLength()-cut-1):text;
  };
  String authoredFolder,rawName,convertedFolder,convertedName;
  splitPath(authored.GetString(),authoredFolder,rawName);
  splitPath(converted.GetString(),convertedFolder,convertedName);
  { // A typed extension ("shot.png") is not part of the frame name.
   Int32 dot=-1;for(Int32 i=convertedName.GetLength()-1;i>0;--i)if(convertedName[i]=='.'){dot=i;break;}
   if(dot>0&&convertedName.GetLength()-dot<=5)convertedName=convertedName.SubStr(0,dot);
  }
  Int32 tokenAt=-1;
  const Bool tokenName=!rawName.IsPopulated()||(rawName.FindFirst(String("$"),&tokenAt)&&tokenAt==0);
  const String prefix=tokenName?String():convertedName+String("_");
  const String fileText=prefix+digits+(out.format==FILTER_PNG?String(".png"):String(".exr"));
  // No folder typed: next to the project. Otherwise the typed folder, absolute or relative to the project.
  const Filename target=convertedFolder.IsPopulated()?Filename(convertedFolder+fileText):vps->doc->GetDocumentPath()+fileText;
  out.file=Canonical(target,vps->doc->GetDocumentPath()) iferr_return;
  if(!GeFExist(out.file.GetDirectory(),true)&&!GeFCreateDirRec(out.file.GetDirectory()))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Save Here: cannot create output folder: ")+out.file.GetDirectory().GetString());
  if(GeFExist(out.file)&&!out.overwrite)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output exists; enable Overwrite Existing Files explicitly."));
  if(out.separate) {
   out.alphaFile=out.file;out.alphaFile.SetSuffix(String());out.alphaFile.SetFile(out.alphaFile.GetFileString()+(out.format==FILTER_PNG?String("_alpha.png"):String("_alpha.exr")));
   if(GeFExist(out.alphaFile)&&!out.overwrite)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Separate alpha file exists; enable Overwrite explicitly."));
  }
  if(effective.GetBool(RDATA_SAVEIMAGE)) {
   const auto native=effective.GetFilename(RDATA_PATH);
   if(!native.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Native Save has no explicit path; cannot exclude an output collision."));
   const auto nativePath=Canonical(FilenameConvertTokens(native,&data),vps->doc->GetDocumentPath()) iferr_return;
   // Conservative until native filename-numbering parity is accepted: separate directories.
   if(nativePath.GetDirectory().GetString().ToLower()==out.file.GetDirectory().GetString().ToLower())
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Use different directories for Cinema Save and Save Here to exclude filename/alpha collisions."));
  }
  const auto options=Effective(b);
  if(OutputMode(b)==OutputLinear) {
   out.look=presentation::MakeSceneLinear(vps->doc,options) iferr_return;
  } else {
   out.look=presentation::Make(vps->doc,options) iferr_return;
  }
  out.beauty=true;
  out.tagExr=out.format==FILTER_EXR&&b.GetBool(ExrTag,true);
  FeedbackContext context;context.document=vps->doc->GetDocumentName().GetString();
  FeedbackDeferred(FeedbackLevel::Info,String("save_here.processing"),Chain(b)+
   String(" | resolved view=")+out.look->viewLabel+String(" display=")+out.look->displayLabel+String(" file=")+out.file.GetString(),context);
 }
 out.enabled=true;
 return maxon::OK;
}
maxon::Result<void> Write(Job& job,Int32 w,Int32 h,BaseThread* thread) {
 iferr_scope;if(!job.enabled)return maxon::OK;
 if(job.beauty) {
  if(!job.look||job.raw.GetCount()!=Int(w)*h*4)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("No complete owned RGBA frame for Save Here."));
  maxon::BaseArray<Vector32> input,converted;input.Resize(w) iferr_return;converted.Resize(w) iferr_return;
  for(Int32 y=0;y<h;++y) {
   if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
   for(Int32 x=0;x<w;++x)input[x]=presentation::PrepareStraight(*job.look,job.raw.GetFirst()+(Int(y)*w+x)*4);
   if(job.look->identity){for(Int32 x=0;x<w;++x)converted[x]=input[x];}
   else job.look->converter.Convert(maxon::ImageConstBuffer(reinterpret_cast<const maxon::Pix*>(input.GetFirst()),maxon::PixelFormats::RGB::F32()),
    maxon::ImageMutableBuffer(reinterpret_cast<maxon::Pix*>(converted.GetFirst()),maxon::PixelFormats::RGB::F32()),w) iferr_return;
   for(Int32 x=0;x<w;++x){auto* p=job.raw.GetFirst()+(Int(y)*w+x)*4;for(Int32 c=0;c<3;++c)p[c]=converted[x][c]*p[3];}
  }
  static volatile LONG sequence=0;
  Filename temporary=job.file;temporary.SetSuffix(String());temporary.SetFile(temporary.GetFileString()+String("_cyclex_part_")+String::UIntToString(UInt64(GetCurrentProcessId()))+String("_")+String::IntToString(Int32(InterlockedIncrement(&sequence)))+(job.format==FILTER_PNG?String(".png"):String(".exr")));
  if(GeFExist(temporary))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Temporary output already exists."));
  Filename alphaTemporary=temporary;alphaTemporary.SetSuffix(String());alphaTemporary.SetFile(alphaTemporary.GetFileString()+(job.format==FILTER_PNG?String("_alpha.png"):String("_alpha.exr")));
  if(job.separate&&GeFExist(alphaTemporary))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Temporary alpha already exists."));
  Bool ownAlpha=false;
  finally {if(GeFExist(temporary))GeFKill(temporary);if(ownAlpha&&GeFExist(alphaTemporary))GeFKill(alphaTemporary);};
  // The shared IPR converter has already baked the view into these pixels.
  // Tag their output display space, not the scene-to-display view transform.
  // For Scene Linear, MakeSceneLinear sets displayProfile to the rendering space.
  // Skip embedding if the profile is itself a display/view transform; the encoder rejects those.
  maxon::ColorProfile outputProfile=job.look->displayProfile;
  if(outputProfile && outputProfile.IsOcioDisplayViewTransform())outputProfile=maxon::ColorProfile();
  Bool profileAttached=false;
  image_output::Save(job.raw.GetFirst(),w,h,temporary,job.format,job.depth,job.alpha,job.straight&&(job.alpha||job.separate),outputProfile,thread,&profileAttached) iferr_return;
  if(outputProfile&&!profileAttached)
   FeedbackDeferred(FeedbackLevel::Warning,String("save_here.profile"),String("The encoder did not accept the output color profile (")+job.look->displayLabel+
    String("); pixels are written in that space without an embedded profile: ")+job.file.GetString());
  if(job.tagExr) {
   // The pixels are in displayLabel's space (rendering space for Scene Linear, the display otherwise).
   const auto primaries=exr_tag::PrimariesFor(job.look->displayLabel);
   Bool tagged=false;
   iferr(tagged=exr_tag::Tag(temporary,primaries))
    FeedbackDeferred(FeedbackLevel::Warning,String("save_here.exr_tag"),String("EXR written without a chromaticities tag: ")+job.file.GetString());
   if(tagged)FeedbackDeferred(FeedbackLevel::Info,String("save_here.exr_tag"),String("EXR tagged with ")+String(exr_tag::Name(primaries))+String(" chromaticities (")+job.look->displayLabel+String(")."));
  }
  if(job.separate){ownAlpha=true;image_output::SaveAlpha(job.raw.GetFirst(),w,h,alphaTemporary,job.format,job.depth,thread) iferr_return;}
  if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
#if defined(_WIN32)
  wchar_t from[32768]{},to[32768]{};NativePath(temporary,from) iferr_return;NativePath(job.file,to) iferr_return;
  if(!MoveFileExW(from,to,job.overwrite?MOVEFILE_REPLACE_EXISTING:0))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot publish output file; the prior destination was retained."));
  if(job.separate) {
   NativePath(alphaTemporary,from) iferr_return;NativePath(job.alphaFile,to) iferr_return;
   if(!MoveFileExW(from,to,job.overwrite?MOVEFILE_REPLACE_EXISTING:0))
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Beauty was published, but separate alpha publication failed. This frame is incomplete."));
  }
#else
  // Atomic rename; without Overwrite an existing destination is kept (RENAME_EXCL).
  char from[32768]{},to[32768]{};NativePath(temporary,from) iferr_return;NativePath(job.file,to) iferr_return;
  if(renamex_np(from,to,job.overwrite?0:RENAME_EXCL)!=0)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot publish output file; the prior destination was retained."));
  if(job.separate) {
   NativePath(alphaTemporary,from) iferr_return;NativePath(job.alphaFile,to) iferr_return;
   if(renamex_np(from,to,job.overwrite?0:RENAME_EXCL)!=0)
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Beauty was published, but separate alpha publication failed. This frame is incomplete."));
  }
#endif
 }
 return maxon::OK;
}
}
